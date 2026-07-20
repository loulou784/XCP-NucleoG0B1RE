#!/usr/bin/env python3
"""Flash a new Application image to the board over XCP-on-CAN.

Reboots the target into the Bootloader (if it isn't already there), erases
the Application flash partition, streams the image, appends the
[length][crc32] integrity trailer the Bootloader checks before ever jumping
into the Application, then resets the target to boot the new image.

Usage:
    python flash_app.py [path/to/Application.bin]
    python flash_app.py -c other_conf.toml path/to/Application.bin
"""

import argparse
import logging
import os
import struct
import time
import zlib

from pyxcp import types
from pyxcp.config import PyXCP
from pyxcp.master import Master

logging.getLogger("pyxcp").setLevel(logging.ERROR)

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
DEFAULT_BIN_PATH = os.path.join(SCRIPT_DIR, "..", "build", "Debug", "Application.bin")

# Must match lib/XcpBasic/boot_handoff.h.
APP_START_ADDRESS = 0x08008000
APP_FLASH_END = 0x08080000
APP_TRAILER_LENGTH_ADDR = APP_FLASH_END - 8
APP_TRAILER_CRC_ADDR = APP_FLASH_END - 4

USER_CMD_ENTER_BOOTLOADER = 0x01

# CC_PROGRAM's payload is limited to kXcpMaxCTO-2 = 6 bytes per classic-CAN
# CTO (see CRO_PROGRAM_MAX_SIZE in XcpBasic.h).
PROGRAM_CHUNK_SIZE = 6

# Must match FLASH_PAGE_SIZE (Bootloader/Core/Src/xcp_flash.c erases whole
# pages). Only erase the pages the image and trailer actually touch, not the
# whole ~480K partition.
FLASH_PAGE_SIZE = 2048

# Each PROGRAM_CLEAR is capped to this many pages per call. The target erases
# synchronously inside the FDCAN RX interrupt (see xcp_flash.c - it must not
# be interleaved with other interrupt activity on this single-bank part), so
# capping the range keeps every single call short enough to comfortably fit
# under pyxcp's default 2s response timeout (worst case ~100ms/page per ST's
# datasheet) instead of needing a bigger timeout for one call covering a
# large image.
ERASE_CHUNK_PAGES = 8

CONNECT_RETRY_TIMEOUT_S = 5.0
CONNECT_RETRY_INTERVAL_S = 0.2


def enter_bootloader(master: Master) -> None:
    """Best-effort: ask a running Application to reboot into the Bootloader.

    If the target is already running the Bootloader, it doesn't implement
    CC_USER_CMD and answers CRC_CMD_UNKNOWN (or the reset races the response
    entirely, giving a timeout) - both are expected and ignored here.
    """
    try:
        master.transport.request(types.Command.USER_CMD, USER_CMD_ENTER_BOOTLOADER)
    except (types.XcpResponseError, types.XcpTimeoutError):
        pass


def reconnect_until_ready(master: Master) -> None:
    """Reconnect after a target reset - it takes the bootloader a moment to
    re-enumerate on the bus.

    A plain CONNECT success isn't proof we're talking to the Bootloader: the
    Application also answers CONNECT normally (just not PROGRAM_START), and
    its reset is deferred ~20ms after acking the ENTER_BOOTLOADER command
    (see XcpUser_Poll in xcp_user.c) so a connect landing in that window
    would otherwise be mistaken for the Bootloader. Only the Bootloader
    advertises the PGM resource (see the CC_CONNECT handler in XcpBasic.c),
    so require that bit before accepting the reconnect.
    """
    deadline = time.monotonic() + CONNECT_RETRY_TIMEOUT_S
    last_error = None
    while time.monotonic() < deadline:
        try:
            response = master.connect()
            if response.resource.pgm:
                return
            last_error = "connected, but to the Application (no PGM resource) - still waiting for the reset"
            try:
                master.disconnect()
            except (types.XcpTimeoutError, types.XcpResponseError):
                pass  # target may have reset mid-disconnect - fine, next connect() retries
        except (types.XcpTimeoutError, types.XcpResponseError) as exc:
            last_error = exc
        time.sleep(CONNECT_RETRY_INTERVAL_S)
    raise TimeoutError(f"target did not come back as the Bootloader after reset: {last_error}")


def stream(master: Master, address: int, data: bytes) -> None:
    master.setMta(address)
    for offset in range(0, len(data), PROGRAM_CHUNK_SIZE):
        chunk = data[offset : offset + PROGRAM_CHUNK_SIZE]
        # MAX_BS_PGM=1 (see CC_PROGRAM_START in XcpBasic.c) - no block mode,
        # every chunk is the only packet of its own one-packet block.
        master.program(chunk, len(chunk), last=True)


def erase_pages(master: Master, start_page: int, page_count: int) -> None:
    """Erase [start_page, start_page+page_count) in ERASE_CHUNK_PAGES-sized
    PROGRAM_CLEAR calls."""
    page = start_page
    end_page = start_page + page_count
    while page < end_page:
        chunk_pages = min(ERASE_CHUNK_PAGES, end_page - page)
        addr = APP_START_ADDRESS + page * FLASH_PAGE_SIZE
        master.setMta(addr)
        master.programClear(mode=0, clear_range=chunk_pages * FLASH_PAGE_SIZE)
        page += chunk_pages


def erase_for_image(master: Master, image_length: int) -> None:
    """Erase only the pages the image and the trailer actually touch,
    instead of the whole partition (see FLASH_PAGE_SIZE comment above)."""
    image_end_page = (image_length - 1) // FLASH_PAGE_SIZE if image_length > 0 else -1
    trailer_page = (APP_TRAILER_LENGTH_ADDR - APP_START_ADDRESS) // FLASH_PAGE_SIZE

    if image_length > 0:
        erase_pages(master, 0, image_end_page + 1)

    if trailer_page > image_end_page:
        erase_pages(master, trailer_page, 1)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("bin_path", nargs="?", default=DEFAULT_BIN_PATH, help="Path to Application.bin")
    parser.add_argument("-c", "--config", default="pyxcp_conf.toml", help="pyxcp config file (default: pyxcp_conf.toml)")
    args = parser.parse_args()

    with open(args.bin_path, "rb") as f:
        image = f.read()

    max_length = APP_TRAILER_LENGTH_ADDR - APP_START_ADDRESS
    if len(image) > max_length:
        raise ValueError(f"{args.bin_path} is {len(image)} bytes, exceeds the {max_length}-byte application partition")

    crc = zlib.crc32(image) & 0xFFFFFFFF
    trailer = struct.pack("<II", len(image), crc)
    print(f"{args.bin_path}: {len(image)} bytes, crc32={crc:08X}")

    app = PyXCP()
    app._read_configuration(args.config, emit_warning=False)

    with Master(app.transport.layer, config=app) as x:
        x.connect()
        enter_bootloader(x)
        reconnect_until_ready(x)

        x.programStart()

        print("Erasing...")
        erase_for_image(x, len(image))

        print("Programming application image...")
        stream(x, APP_START_ADDRESS, image)

        print("Writing length+crc32 trailer...")
        stream(x, APP_TRAILER_LENGTH_ADDR, trailer)

        x.programReset()

    print("Done.")


if __name__ == "__main__":
    main()
