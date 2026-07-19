#!/usr/bin/env python3
"""Set the LED blink rate on the target via XCP over CAN.

Usage:
    python set_blink_rate.py <blink_rate_ms>
    python set_blink_rate.py -c other_conf.toml 250
"""

import argparse
import logging
import os
import struct
import subprocess

from pyxcp.config import PyXCP
from pyxcp.master import Master

logging.getLogger("pyxcp").setLevel(logging.ERROR)

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
ELF_PATH   = os.path.join(SCRIPT_DIR, "..", "build", "Debug", "Application", "Application.elf")
SYMBOL     = "blink_period_ms"


def symbol_address(elf: str, name: str) -> int:
    out = subprocess.run(
        ["arm-none-eabi-nm", elf],
        capture_output=True, text=True, check=True
    ).stdout
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[2] == name:
            return int(parts[0], 16)
    raise RuntimeError(f"Symbol '{name}' not found in {elf}")


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("blink_rate_ms", type=int, help="LED blink period in milliseconds")
parser.add_argument("-c", "--config", default="pyxcp_conf.toml", help="pyxcp config file (default: pyxcp_conf.toml)")
args = parser.parse_args()

address = symbol_address(ELF_PATH, SYMBOL)
print(f"{SYMBOL} @ 0x{address:08X}  →  {args.blink_rate_ms} ms")

app = PyXCP()
app._read_configuration(args.config, emit_warning=False)

with Master(app.transport.layer, config=app) as x:
    x.connect()
    x.setMta(address)
    x.download(struct.pack("<I", args.blink_rate_ms))
    x.disconnect()

print("Done.")
