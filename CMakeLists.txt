cmake_minimum_required(VERSION 3.22)
project(XCP-NucleoG0B1RE NONE)

include(ExternalProject)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# ─── Sub-project source / binary directories ─────────────────────────────────

set(BOOTLOADER_SRC  ${CMAKE_SOURCE_DIR}/Bootloader)
set(APPLICATION_SRC ${CMAKE_SOURCE_DIR}/Application)
set(BOOTLOADER_BIN  ${CMAKE_BINARY_DIR}/Bootloader)
set(APPLICATION_BIN ${CMAKE_BINARY_DIR}/Application)

# ─── Output artefact paths ───────────────────────────────────────────────────

set(BOOTLOADER_ELF  ${BOOTLOADER_BIN}/Bootloader.elf)
set(APPLICATION_ELF ${APPLICATION_BIN}/Application.elf)
set(BOOTLOADER_HEX    ${CMAKE_BINARY_DIR}/Bootloader.hex)
set(APPLICATION_HEX   ${CMAKE_BINARY_DIR}/Application.hex)
set(BOOTLOADER_PADDED  ${CMAKE_BINARY_DIR}/Bootloader_padded.bin)
set(APPLICATION_BINF   ${CMAKE_BINARY_DIR}/Application.bin)
# Produced by Application/CMakeLists.txt's own POST_BUILD step (padded to
# the full partition size, [length][crc32] trailer already patched in) -
# always in sync with Application.elf, however that target gets built.
set(APPLICATION_PADDED ${APPLICATION_BIN}/Application_padded.bin)
set(COMBINED_BIN       ${CMAKE_BINARY_DIR}/XCP-NucleoG0B1RE.bin)

# ─── Required tools ──────────────────────────────────────────────────────────

find_program(ARM_OBJCOPY arm-none-eabi-objcopy REQUIRED)

# ─── Bootloader sub-project ──────────────────────────────────────────────────

ExternalProject_Add(Bootloader
    SOURCE_DIR      ${BOOTLOADER_SRC}
    BINARY_DIR      ${BOOTLOADER_BIN}
    CMAKE_ARGS
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
        -DCMAKE_TOOLCHAIN_FILE=${BOOTLOADER_SRC}/cmake/gcc-arm-none-eabi.cmake
    BUILD_ALWAYS    TRUE
    INSTALL_COMMAND ""
)

# ─── Application sub-project ─────────────────────────────────────────────────

ExternalProject_Add(Application
    SOURCE_DIR      ${APPLICATION_SRC}
    BINARY_DIR      ${APPLICATION_BIN}
    CMAKE_ARGS
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
        -DCMAKE_TOOLCHAIN_FILE=${APPLICATION_SRC}/cmake/gcc-arm-none-eabi.cmake
    BUILD_ALWAYS    TRUE
    INSTALL_COMMAND ""
)

# ─── Combined image ───────────────────────────────────────────────────────────
#
#  Bootloader : 0x08000000  (32 KB)
#  Application: 0x08008000 (480 KB, ending in an 8-byte [length][crc32]
#               trailer the Bootloader validates before jumping to it)
#
#  Produces:
#    XCP-NucleoG0B1RE.bin  – flat binary for OpenOCD "program ... 0x08000000",
#                            already carries a valid trailer so flashing it
#                            with a debugger boots straight into the
#                            Application - no flash_app.py run needed after.
#    Bootloader.hex / Application.hex  – individual Intel HEX files
#    (Application.hex/.elf are the raw, unpadded build - flash_app.py reads
#    Application.bin directly and computes its own trailer over the wire)
#
add_custom_target(combined_image ALL
    # Pad bootloader binary to exactly 32 KB (fills up to address 0x08008000).
    # --remove-section the two empty CubeMX/newlib TLS sections first: they
    # carry no content but this objcopy version still gives them a load
    # address equal to their (RAM) run address, which --pad-to then treats
    # as part of the range to pad - without this, gap-fill spans the entire
    # gap between FLASH and RAM (hundreds of MB) instead of stopping at 32K.
    COMMAND ${ARM_OBJCOPY} -O binary
            --remove-section=.tdata --remove-section=.tbss
            --pad-to=0x08008000 --gap-fill=0xFF
            ${BOOTLOADER_ELF} ${BOOTLOADER_PADDED}
    # Application flat binary (raw, unpadded - what flash_app.py streams).
    # --remove-section=.app_trailer: that section's real, intentional LMA
    # sits at the very end of the partition (see STM32G0B1XX_FLASH.ld), so
    # leaving it in would make even a plain -O binary dump span the whole
    # 480 KB (gap-filled with zeros) instead of stopping at the actual end
    # of code/data - exactly what APPLICATION_PADDED below is for instead.
    COMMAND ${ARM_OBJCOPY} -O binary
            --remove-section=.app_trailer --remove-section=.tdata --remove-section=.tbss
            ${APPLICATION_ELF} ${APPLICATION_BINF}
    # APPLICATION_PADDED (padded to the full partition, trailer patched in)
    # is produced by Application/CMakeLists.txt's own POST_BUILD step, which
    # already ran as part of the Application dependency above.
    # Concatenate: padded bootloader (32 KB) || padded application+trailer (480 KB)
    COMMAND sh -c "cat ${BOOTLOADER_PADDED} ${APPLICATION_PADDED} > ${COMBINED_BIN}"
    # Individual Intel HEX files
    COMMAND ${ARM_OBJCOPY} -O ihex ${BOOTLOADER_ELF}  ${BOOTLOADER_HEX}
    COMMAND ${ARM_OBJCOPY} -O ihex ${APPLICATION_ELF} ${APPLICATION_HEX}
    DEPENDS Bootloader Application
    COMMENT "Combining Bootloader + Application → XCP-NucleoG0B1RE.bin"
    VERBATIM
)
