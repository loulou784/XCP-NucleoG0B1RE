cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME Application)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    ${CMAKE_SOURCE_DIR}/../lib/XcpBasic/XcpBasic.c
    ${CMAKE_SOURCE_DIR}/../lib/XcpBasic/xcp_can.c
    ${CMAKE_SOURCE_DIR}/../lib/XcpBasic/xcp_par.c
    Core/Src/xcp_user.c
    Core/Src/app_trailer.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
    ${CMAKE_SOURCE_DIR}/../lib/XcpBasic
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
    XCP_ENABLE_USER_COMMAND
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

# Patches a real [length][crc32] trailer into Application.elf itself (not
# just a derived .bin copy) so that ANY way of flashing the ELF - the
# top-level combined_image, or VS Code's "Flash & Debug" launch config,
# which streams Application.elf straight to the target via loadFiles,
# bypassing the combined .bin entirely - gets a valid trailer. Runs after
# every link of this target, however it's triggered (this project standalone
# or via the top-level orchestrator), so it can never go stale relative to
# Application.elf. CRC-32/ISO-HDLC (what gzip and Python's zlib.crc32 both
# use, and what Bootloader/Core/Src/crc32.c implements) comes straight out
# of gzip's own trailer - no CRC math reimplemented here.
#
# --remove-section the two empty CubeMX/newlib TLS sections first: with
# --gap-fill, objcopy spans from the lowest to the *highest* LMA across all
# sections, and these two carry no content but still get a load address
# equal to their (RAM) run address - without stripping them, gap-fill spans
# the gap between FLASH and RAM (hundreds of MB) instead of stopping at the
# actual end of the partition (see CMakeLists.txt's combined_image target,
# which hit the exact same objcopy behavior for the Bootloader).
#
# Steps: (1) dump a padded flat binary purely to compute the crc32/length
# over the real code/data span (trailer bytes excluded from the hash, so it
# doesn't matter that they're still the placeholder at this point); (2)
# compute the 8-byte [length][crc32] trailer from that dump; (3) patch it
# into Application.elf's own .app_trailer section with --update-section -
# the ELF is now the single source of truth; (4) regenerate
# Application_padded.bin from the now-patched ELF, so it can never diverge
# from the ELF's trailer.
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary
            --remove-section=.tdata --remove-section=.tbss
            --gap-fill=0xFF
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_CURRENT_BINARY_DIR}/Application_padded.bin
    COMMAND sh -c "set -e; f=${CMAKE_CURRENT_BINARY_DIR}/Application_padded.bin; g=${CMAKE_CURRENT_BINARY_DIR}/.app_trailer.gz.tmp; t=${CMAKE_CURRENT_BINARY_DIR}/.app_trailer.bin; size=$(wc -c < $f); hashlen=$((size - 8)); head -c $hashlen $f | gzip -c | tail -c 8 > $g; tail -c 4 $g > $t; head -c 4 $g >> $t; rm -f $g; echo Application.elf: trailer computed over $hashlen bytes"
    COMMAND ${CMAKE_OBJCOPY} --update-section .app_trailer=${CMAKE_CURRENT_BINARY_DIR}/.app_trailer.bin
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
    COMMAND ${CMAKE_OBJCOPY} -O binary
            --remove-section=.tdata --remove-section=.tbss
            --gap-fill=0xFF
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_CURRENT_BINARY_DIR}/Application_padded.bin
    COMMENT "Patching [length][crc32] trailer into Application.elf and Application_padded.bin"
    VERBATIM
)
