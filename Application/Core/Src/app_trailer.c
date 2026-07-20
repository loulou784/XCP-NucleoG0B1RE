/*----------------------------------------------------------------------------
| Project: XCPBasicExample
|
| Description:   Reserves the [length][crc32] trailer the Bootloader
|                 validates before jumping to the Application (see
|                 lib/XcpBasic/boot_handoff.h). Placed at a fixed address by
|                 Application/STM32G0B1XX_FLASH.ld; this placeholder content
|                 is never read by any running code - it exists purely so
|                 the linker reserves 8 real (loadable) bytes there. The
|                 real [length][crc32] values are patched in by a
|                 POST_BUILD step in CMakeLists.txt after every link, so
|                 they're always present and up to date.
----------------------------------------------------------------------------*/
#include <stdint.h>

__attribute__((section(".app_trailer"), used))
const uint8_t g_appTrailer[8] = {0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU};
