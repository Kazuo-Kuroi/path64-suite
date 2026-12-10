set(probe_dir "${CMAKE_CURRENT_BINARY_DIR}/ia64-object-check")
file(MAKE_DIRECTORY "${probe_dir}")

function(make_whirl name definition optimization)
    set(stem "${probe_dir}/${name}-${optimization}")
    file(WRITE "${stem}.c" "${definition}\n")
    execute_process(
        COMMAND "${C_FRONTEND}" -quiet "-${optimization}"
            -spinfile "${stem}.spin" "${stem}.c"
        RESULT_VARIABLE status)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "GCC rejected ${name} at ${optimization} (${status})")
    endif()
    execute_process(COMMAND "${WGEN}" "-fS,${stem}.spin" "-fB,${stem}.B"
        RESULT_VARIABLE status)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "wgen rejected ${name} at ${optimization} (${status})")
    endif()
    set(input_stem "${stem}" PARENT_SCOPE)
endfunction()

function(check_object name definition optimization expected_text)
    make_whirl("${name}" "${definition}" "${optimization}")
    set(object "${input_stem}.o")
    file(REMOVE "${object}")
    execute_process(COMMAND "${BACKEND}" "${input_stem}.B" "${object}"
        RESULT_VARIABLE status)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "IA-64 code generation failed for ${name} (${status})")
    endif()

    file(READ "${object}" ident LIMIT 7 HEX)
    file(READ "${object}" kind OFFSET 16 LIMIT 4 HEX)
    file(READ "${object}" flags OFFSET 48 LIMIT 4 HEX)
    file(READ "${object}" text OFFSET 64 LIMIT 16 HEX)
    # One global STT_FUNC symbol in .text at value 0, size 16.
    file(READ "${object}" symbol OFFSET 104 LIMIT 24 HEX)
    file(STRINGS "${object}" names REGEX "^${name}$")
    if(NOT ident STREQUAL "7f454c46020101" OR
       NOT kind STREQUAL "01003200" OR NOT flags STREQUAL "10000000" OR
       NOT symbol STREQUAL "010000001200010000000000000000001000000000000000" OR
       NOT names STREQUAL "${name}")
        message(FATAL_ERROR "${object} has unexpected ELF metadata")
    endif()
    if(NOT text STREQUAL expected_text)
        message(FATAL_ERROR "${object} has unexpected IA-64 instruction bytes: ${text}")
    endif()
endfunction()

# Explicit MIB bundles with a trailing stop and br.ret through b0.
foreach(opt O0 O2)
    check_object(sum "long sum(long a, long b) { return a + b; }"
        "${opt}" "11000000010080008500408008008404")
endforeach()
check_object(difference "long difference(long a, long b) { return a - b; }"
    O2 "1100000001008000850a408008008404")
check_object(identity "long identity(long a) { return a; }"
    O2 "11000000010080008000428008008404")

make_whirl(product "long product(long a, long b) { return a * b; }" O2)
file(REMOVE "${input_stem}.o")
execute_process(COMMAND "${BACKEND}" "${input_stem}.B" "${input_stem}.o"
    RESULT_VARIABLE status ERROR_VARIABLE diagnostic)
if(NOT status STREQUAL "1" OR NOT diagnostic MATCHES "expected one externally visible"
   OR EXISTS "${input_stem}.o")
    message(FATAL_ERROR "Unsupported WHIRL produced an unexpected result (${status}): ${diagnostic}")
endif()
