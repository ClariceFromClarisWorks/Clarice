cmake_minimum_required(VERSION 3.16)
project(Clarice C ASM)
if(CLARICE_OFFLINE_INSTALLER)
    set(APP_ICONS InstallerIcons.r)
    set(APP_CREATOR CLIN)
    set(INSTALLER_RESOURCE Installer.r)
else()
    set(APP_ICONS Icons.r)
    if(CLARICE_AWK_WORKER)
        set(APP_CREATOR CAWK)
    else()
        set(APP_CREATOR CLRC)
    endif()
endif()
if(CLARICE_AWK_WORKER)
    set(APP_RESOURCE Awk.r)
else()
    set(APP_RESOURCE App.r)
    set(UPDATE_RESOURCE SelfUpdate.r)
endif()
add_application(
    Clarice
    app.c
    hardware.c
    shell.c
    sizes.c
    reflow.c
    planes-unrolled.S
    kernels.S
    checksum.S
    ${APP_RESOURCE}
    ${APP_ICONS}
    ${UPDATE_RESOURCE}
    ${INSTALLER_RESOURCE}
    TYPE
    APPL
    CREATOR
    ${APP_CREATOR})
# Retro68's Rez rule tracks App.r itself, but not its included build stamp.
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${APP_RESOURCE}.rsrc.bin"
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
# Keep symbols in the companion ELF. Inline MacsBug names otherwise
# occupy application memory for as long as their code remains loaded.
target_link_options(Clarice PRIVATE -Wl,--gc-sections -Wl,--wrap=fiprintf)
if(CLARICE_OFFLINE_INSTALLER)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lean.ld"
        "SECTIONS { /DISCARD/ : { *(.text.*.macsbug) } } INSERT BEFORE .text;\n")
    target_link_options(Clarice PRIVATE -Wl,--mac-single)
else()
    # Retro68 reserves CODE 1 for startup and CODE 2 for ordinary application
    # code. Keep the prompt, renderer, file copy and common interpreter paths
    # there. Leave newly added functions resident until measured on a 68000.
    set(layout "${CMAKE_CURRENT_BINARY_DIR}/lean.ld")
    # Stream formatting and scanning can run inside an allocation-heavy
    # command. Keep newlib resident so first use never borrows memory from
    # the recovery reserve.

    # An explicit empty map disables Retro68's automatic grouping. Otherwise
    # implicit output segments can collide with the numbered groups below.
    set(segments "${CMAKE_CURRENT_BINARY_DIR}/runtime.seg")
    file(WRITE "${segments}" "")
    target_link_options(Clarice PRIVATE "-Wl,--mac-segments,${segments}")
    set_property(TARGET Clarice APPEND PROPERTY LINK_DEPENDS "${layout}" "${segments}")

    # Match Retro68's alignment and exception-frame trailer for each additional
    # CODE resource. Assign sections before the general CODE 2 wildcard can
    # collect them. Each call groups routines used together on first entry.
    file(WRITE "${layout}"
        "SECTIONS { /DISCARD/ : { *(.text.*.macsbug) } } INSERT BEFORE .code00001;\n")
    # A renamed section must not silently produce an empty group or combine
    # unrelated segments. Recheck placement when the pinned compiler changes.
    function(clarice_segment id)
        file(APPEND "${layout}" "SECTIONS { .code${id} : {\n    FILL(0x4E71);\n")
        foreach(group IN LISTS ARGN)
            separate_arguments(fields UNIX_COMMAND "${group}")
            list(POP_FRONT fields object)
            list(TRANSFORM fields PREPEND ".text.")
            list(JOIN fields " " sections)
            file(APPEND "${layout}" "    *${object}.c.obj(${sections})\n")
        endforeach()
        file(APPEND "${layout}"
            "    . = ALIGN(4);\n"
            "    __EH_FRAME_BEGIN__${id} = .;\n"
            "    LONG(0);\n"
            "    . += 32;\n"
            "    LONG(__EH_FRAME_BEGIN__${id} - .);\n"
            "} ASSERT(SIZEOF(.code${id}) > 80 && SIZEOF(.code${id}) <= 6144, "
            "\"Review size of CODE ${id}\") } INSERT BEFORE .code00002;\n")
    endfunction()

    # Separate the menu, dialogs, Preferences and diagnostics.
    clarice_segment(00003
        "app app_scroll_bench scroll_report")
    clarice_segment(00004
        "app remote_settings_dialog* native_launch app_script_dialog dialog_peer
         REMOTE_PASSWORD_FILTER SCRIPT_DIALOG_KEY")
    clarice_segment(00005
        "app app_preferences pref_hex_digit pref_prompt_valid preference_number")
    clarice_segment(00006
        "app menu")
    clarice_segment(00007
        "app preferences_window set_fill_window fill_window service_preferences PREF_KEY_FILTER
         prefs_sibling")

    # Separate listing, help, devices, volumes, installation and HFS operations.
    clarice_segment(00008
        "shell list_collect format_created list_child list_recursive list_measure
         format_decimal_field list_heading")
    clarice_segment(00009
        "shell selftest help_format* shell_save_transcript finder_candidate builtin_help
         selected_document shell_view_document help_output")
    clarice_segment(00010
        "shell sys_input sys_lookup device_name sys_child sound_device slot_number device_present
         adb_address adb_devices* sys_read slot_board sys_available slot_devices slot_connectors
         device_index sys_close sys_slot")
    clarice_segment(00011
        "shell volume_command volume_preflight volume_for_drive* volume_check drive_number
         volume_name volume_path_in_use")
    clarice_segment(00012
        "shell command_replace_mode appinstall_command command_same_image update_application_path
         command_install_resume* command_paths_for command_source command_install_hint
         command_restore command_check_native command_recovery")
    clarice_segment(00013
        "shell cli_replace_begin parse cli_replace_commit cli_file_resize cli_native_rename
         cli_native_move link_target cli_remove shell_rename cli_temp_create relocate_cwd_pair
         shell_relocate_cwd cli_native_nth cli_native_lock cli_native_mkdir cli_native_set
         cli_native_create cli_native_delete cli_native_write cli_native_read cli_native_close")

    # Keep syntax-tree operations resident. Loading them while a command
    # owns its image can split the heap and prevent a second launch after
    # cancellation. Shell tests, arithmetic and parsing can load separately.
    clarice_segment(00014
        "shell sh_test sh_scoped_utility sh_pattern sh_set sh_quote_pattern sh_show_defaults
         sh_quote_value sh_input sh_position_index sh_function_new sh_print_alias sh_option
         sh_unset_error* sh_alias_value")
    clarice_segment(00015
        "shell sh_arith"
        "arithm arithm_expr shift binop comp ternary mrsh_arithm_expr_destroy factor equal
         peek_assign_op parse_str mrsh_parse_arithm_expr expect_char consume_whitespace
         mrsh_arithm_cond_create mrsh_arithm_binop_create mrsh_arithm_assign_create
         mrsh_arithm_expr_get_variable mrsh_arithm_expr_get_unop mrsh_arithm_expr_get_cond
         mrsh_arithm_expr_get_binop mrsh_arithm_expr_get_assign mrsh_arithm_unop_create
         mrsh_arithm_expr_get_literal parse_char mrsh_arithm_variable_create logical_and bitwise_xor
         bitwise_or bitwise_and mrsh_arithm_literal_create")
    clarice_segment(00016
        "program expect_here_document expect_do_group is_word_quoted sequential_sep"
        "word arithmetic_word double_quotes back_quotes word_list"
        "sizes format_size"
        "parser parser_set_error read_continuation_line parser_oom mrsh_parser_with_reader
         mrsh_parser_with_fd"
        "reflow advance")
    # Keep the larger verification frames out of ordinary removals and
    # recursive copies. Only cross-volume folder moves need both segments.
    clarice_segment(00017
        "shell check_directory_removal copy_one remove_one*")
    clarice_segment(00018
        "shell finish_move verify_fork*")
endif()
target_link_options(Clarice PRIVATE "-Wl,-T,${CMAKE_CURRENT_BINARY_DIR}/lean.ld")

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

if(NOT CLARICE_AWK_WORKER)
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/SelfUpdate.r.rsrc.bin"
        APPEND
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../work/update-command/clarice.clx"
                "${CMAKE_CURRENT_SOURCE_DIR}/../work/update-command/SelfUpdateData.r")
endif()

if(CLARICE_AWK_WORKER)
    target_compile_definitions(Clarice PRIVATE CLARICE_AWK_WORKER)
elseif(CLARICE_AWK_STAMP AND NOT CLARICE_OFFLINE_INSTALLER)
    target_compile_definitions(Clarice PRIVATE CLARICE_AWK_CLIENT)
    target_compile_options(Clarice PRIVATE -include ${CLARICE_AWK_STAMP})
endif()
