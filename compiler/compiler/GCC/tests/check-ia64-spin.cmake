foreach(opt O0 O2)
    foreach(lang c cc)
        if(lang STREQUAL "c")
            set(frontend "${C_FRONTEND}")
            set(symbol "ia64_probe")
        elseif(CXX_FRONTEND)
            set(frontend "${CXX_FRONTEND}")
            set(symbol "ia64_cxx_probe")
        else()
            continue()
        endif()

        set(spin "${CMAKE_CURRENT_BINARY_DIR}/ia64-${opt}-${lang}.spin")
        execute_process(
            COMMAND "${frontend}" -quiet "-${opt}" -spinfile "${spin}"
                "${CMAKE_CURRENT_LIST_DIR}/ia64-spin.${lang}"
            RESULT_VARIABLE result)
        if(NOT result STREQUAL "0")
            message(FATAL_ERROR "IA-64 ${lang} gspin ${opt} failed (${result})")
        endif()
        file(STRINGS "${spin}" symbols REGEX "${symbol}")
        if(NOT symbols)
            message(FATAL_ERROR "IA-64 ${lang} gspin ${opt} is missing ${symbol}")
        endif()

        set(whirl "${CMAKE_CURRENT_BINARY_DIR}/ia64-${opt}-${lang}.B")
        file(REMOVE "${whirl}")
        execute_process(
            COMMAND "${WGEN}" "-fS,${spin}" "-fB,${whirl}"
                -TARG:abi=i64:isa=intel1:processor=itanium
            RESULT_VARIABLE result)
        if(NOT result STREQUAL "0")
            message(FATAL_ERROR "IA-64 ${lang} WHIRL ${opt} failed (${result})")
        endif()

        # ELF64, little-endian, EM_IA_64, EF_IA_64_ABI64.
        file(READ "${whirl}" ident LIMIT 7 HEX)
        file(READ "${whirl}" machine OFFSET 18 LIMIT 2 HEX)
        file(READ "${whirl}" flags OFFSET 48 LIMIT 4 HEX)
        if(NOT ident STREQUAL "7f454c46020101" OR
           NOT machine STREQUAL "3200" OR NOT flags STREQUAL "10000000")
            message(FATAL_ERROR "IA-64 ${lang} WHIRL ${opt} has an unexpected ELF header")
        endif()
        file(STRINGS "${whirl}" sections NO_HEX_CONVERSION REGEX "[.]WHIRL[.]")
        if(lang STREQUAL "c")
            # The 80-bit encoding of 1 + 2^-63 distinguishes this from double.
            file(READ "${whirl}" contents HEX)
            if(NOT contents MATCHES "0100000000000080ff3f")
                message(FATAL_ERROR "IA-64 C WHIRL ${opt} lost long double precision")
            endif()
        endif()
        foreach(section pu_section globals dst strtab)
            if(NOT "${sections}" MATCHES "[.]WHIRL[.]${section}")
                message(FATAL_ERROR "IA-64 ${lang} WHIRL ${opt} is missing ${section}")
            endif()
        endforeach()
        file(STRINGS "${whirl}" symbols NO_HEX_CONVERSION REGEX "${symbol}")
        if(NOT symbols)
            message(FATAL_ERROR "IA-64 ${lang} WHIRL ${opt} is missing ${symbol}")
        endif()

        if(IR_READER)
            execute_process(COMMAND "${IR_READER}" "${whirl}"
                RESULT_VARIABLE result OUTPUT_VARIABLE dump)
            if(NOT result STREQUAL "0" OR
               NOT dump MATCHES "FUNC_ENTRY[^\n]*${symbol}" OR
               NOT dump MATCHES "I8ADD")
                message(FATAL_ERROR "IA-64 ${lang} WHIRL ${opt} could not be read (${result})")
            endif()
        endif()
    endforeach()
endforeach()

set(rejected "${CMAKE_CURRENT_BINARY_DIR}/ia64-rejected.B")
file(REMOVE "${rejected}")
execute_process(
    COMMAND "${WGEN}" "-fS,${CMAKE_CURRENT_BINARY_DIR}/ia64-O0-c.spin"
        "-fB,${rejected}" -TARG:abi=i32
    RESULT_VARIABLE result ERROR_VARIABLE diagnostic)
if(NOT result STREQUAL "2" OR NOT diagnostic MATCHES "i32" OR EXISTS "${rejected}")
    message(FATAL_ERROR "IA-64 WHIRL failed to reject i32 (${result}): ${diagnostic}")
endif()

set(big_endian "${CMAKE_CURRENT_BINARY_DIR}/ia64-big-endian.spin")
execute_process(
    COMMAND "${C_FRONTEND}" -quiet -O0 -mbig-endian -spinfile "${big_endian}"
        "${CMAKE_CURRENT_LIST_DIR}/ia64-spin.c"
    RESULT_VARIABLE result)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "IA-64 big-endian gspin failed (${result})")
endif()
execute_process(
    COMMAND "${WGEN}" "-fS,${big_endian}" "-fB,${rejected}"
    RESULT_VARIABLE result ERROR_VARIABLE diagnostic)
if(NOT result STREQUAL "2" OR NOT diagnostic MATCHES "little-endian" OR EXISTS "${rejected}")
    message(FATAL_ERROR "IA-64 WHIRL failed to reject big-endian input (${result}): ${diagnostic}")
endif()
