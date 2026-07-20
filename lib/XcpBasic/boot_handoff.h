/*----------------------------------------------------------------------------
| Project: XCPBasicExample
|
| Description:   Shared constants between the Bootloader and the Application:
|                 - the Application flash partition and its trailing
|                   [length][crc32] integrity record
|                 - the RAM "enter bootloader" handoff flag
|
|                 Both projects include this single file so the two sides
|                 can never disagree on an address or magic value.
----------------------------------------------------------------------------*/
#ifndef BOOT_HANDOFF_H
#define BOOT_HANDOFF_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Flash partition layout (see also both STM32G0B1XX_FLASH.ld). */
#define APP_START_ADDRESS         0x08008000UL
#define APP_FLASH_END             0x08080000UL /* one past the last app byte */

/* Trailing 8-byte integrity record, written by the flashing host as part of
   the image: a little-endian uint32 length (bytes from APP_START_ADDRESS)
   followed by a little-endian uint32 CRC-32/ISO-HDLC (zlib.crc32-compatible)
   over exactly that many bytes. Placed right at the end of flash - safe
   now that Bootloader/Core/Src/xcp_flash.c's erase is dual-bank aware (see
   EraseRange there for why an address this far into the upper half of
   flash needs FLASH_BANK_2, not FLASH_BANK_1, on this part). */
#define APP_TRAILER_LENGTH_ADDR   (APP_FLASH_END - 8UL)
#define APP_TRAILER_CRC_ADDR      (APP_FLASH_END - 4UL)

/* RAM word the Application writes before resetting into the Bootloader, and
   the Bootloader reads (then clears) at startup. Placed in the dedicated
   .boot_flag linker section so it survives a warm reset (excluded from the
   .bss zero-fill / .data copy startup loops) - see STM32G0B1XX_FLASH.ld. */
#define BOOT_FLAG_ADDRESS         0x20000000UL
#define BOOT_FLAG_MAGIC           0xB007C0DEUL

static inline uint32_t BootFlag_IsSet(void)
{
  return (*(volatile uint32_t *)BOOT_FLAG_ADDRESS) == BOOT_FLAG_MAGIC;
}

static inline void BootFlag_Set(void)
{
  *(volatile uint32_t *)BOOT_FLAG_ADDRESS = BOOT_FLAG_MAGIC;
}

static inline void BootFlag_Clear(void)
{
  *(volatile uint32_t *)BOOT_FLAG_ADDRESS = 0UL;
}

#ifdef __cplusplus
}
#endif

#endif /* BOOT_HANDOFF_H */
