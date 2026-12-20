cmake_minimum_required(VERSION 3.16)
project(Clarice C ASM)
if(CLARICE_OFFLINE_INSTALLER)
    set(APP_ICONS InstallerIcons.r)
    set(APP_CREATOR CLIN)
    set(INSTALLER_RESOURCE Installer.r)
else()
    set(APP_ICONS Icons.r)
    set(APP_CREATOR CLRC)
endif()
add_application(
    Clarice
    app.c
    hardware.c
    shell.c
    sizes.c
    reflow.c
    planes-unrolled.S
    glyph-planes.S
    kernels.S
    checksum.S
    App.r
    ${APP_ICONS}
    SelfUpdate.r
    ${INSTALLER_RESOURCE}
    TYPE
    APPL
    CREATOR
    ${APP_CREATOR})
# Retro68's Rez rule tracks App.r itself, but not its included build stamp.
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/App.r.rsrc.bin"
    APPEND
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/update/version.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/shell-help.inc")
target_compile_options(
    Clarice
    PRIVATE -Os
            -m68000
            -Wall
            -Wextra
            -Werror
            -Wno-multichar
            -Wno-misleading-indentation
            -ffunction-sections
            -fdata-sections)
# Keep symbols in the companion ELF. Inline MacsBug names would occupy
# application heap for the entire session in this single-segment build.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lean.ld"
    "SECTIONS { /DISCARD/ : { *(.text.*.macsbug) } } INSERT BEFORE .text;\n")
set_target_properties(Clarice PROPERTIES LINK_FLAGS "-Wl,-gc-sections -Wl,--mac-single -Wl,--wrap=fiprintf -Wl,-T,${CMAKE_CURRENT_BINARY_DIR}/lean.ld")

target_sources(
    Clarice
    PRIVATE vendor/mrsh/ast.c
            vendor/mrsh/array.c
            vendor/mrsh/buffer.c
            vendor/mrsh/arithm.c
            vendor/mrsh/parser/parser.c
            vendor/mrsh/parser/program.c
            vendor/mrsh/parser/word.c
            vendor/mrsh/parser/arithm.c)
target_include_directories(Clarice PRIVATE vendor/mrsh/include)
set_source_files_properties(vendor/mrsh/parser/parser.c PROPERTIES COMPILE_OPTIONS
                                                                   -Wno-unused-parameter)

# Offline installation launcher only; the ordinary core gets no installer code.
if(CLARICE_OFFLINE_INSTALLER)
    target_sources(Clarice PRIVATE update/vendor/libutil/sha256.c)
    target_compile_definitions(Clarice PRIVATE CLARICE_OFFLINE_INSTALLER=1
                                               CLARICE_SHA256_BIG_ENDIAN_COPY=1)
    target_include_directories(Clarice PRIVATE ../work/update-command ../work/install-ux)
    target_compile_options(Clarice PRIVATE -Wno-unused-function -Wno-sign-compare)
endif()

add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/SelfUpdate.r.rsrc.bin"
    APPEND
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../work/update-command/clarice.clx"
            "${CMAKE_CURRENT_SOURCE_DIR}/../work/update-command/SelfUpdateData.r")
