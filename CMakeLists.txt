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
set(BOOTLOADER_PADDED ${CMAKE_BINARY_DIR}/Bootloader_padded.bin)
set(APPLICATION_BINF  ${CMAKE_BINARY_DIR}/Application.bin)
set(COMBINED_BIN      ${CMAKE_BINARY_DIR}/XCP-NucleoG0B1RE.bin)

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
#  Application: 0x08008000 (480 KB)
#
#  Produces:
#    XCP-NucleoG0B1RE.bin  – flat binary for OpenOCD "program ... 0x08000000"
#    Bootloader.hex / Application.hex  – individual Intel HEX files
#
add_custom_target(combined_image ALL
    # Pad bootloader binary to exactly 32 KB (fills up to address 0x08008000)
    COMMAND ${ARM_OBJCOPY} -O binary
            --pad-to=0x08008000 --gap-fill=0xFF
            ${BOOTLOADER_ELF} ${BOOTLOADER_PADDED}
    # Application flat binary
    COMMAND ${ARM_OBJCOPY} -O binary ${APPLICATION_ELF} ${APPLICATION_BINF}
    # Concatenate: padded bootloader (32 KB) || application
    COMMAND sh -c "cat ${BOOTLOADER_PADDED} ${APPLICATION_BINF} > ${COMBINED_BIN}"
    # Individual Intel HEX files
    COMMAND ${ARM_OBJCOPY} -O ihex ${BOOTLOADER_ELF}  ${BOOTLOADER_HEX}
    COMMAND ${ARM_OBJCOPY} -O ihex ${APPLICATION_ELF} ${APPLICATION_HEX}
    DEPENDS Bootloader Application
    COMMENT "Combining Bootloader + Application → XCP-NucleoG0B1RE.bin"
    VERBATIM
)
