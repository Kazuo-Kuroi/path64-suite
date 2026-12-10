if(NOT IA64_AS OR NOT IA64_LD)
    message(FATAL_ERROR
        "Configure PATH64_IA64_ASSEMBLER and PATH64_IA64_LINKER with GNU IA-64 binutils")
endif()

set(probe "${CMAKE_CURRENT_BINARY_DIR}/ia64-link-check")
file(MAKE_DIRECTORY "${probe}")
file(WRITE "${probe}/sum.c" "long sum(long a, long b) { return a + b; }\n")

function(run)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${probe}"
        RESULT_VARIABLE status)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "IA-64 link check failed (${status}): ${ARGN}")
    endif()
endfunction()

run("${IA64_AS}" -o start.o "${CMAKE_CURRENT_LIST_DIR}/ia64-link-start.s")
set(ENV{PATH64_IA64_LINKER} "${IA64_LD}")
run("${PATHCC}" -O2 -c sum.c -o sum.o)
run("${PATHCC}" -O2 -nostdlib -Wl,-e,_start start.o sum.c -o sum-ia64)
run("${IA64_LD}" -m elf64_ia64 -static -e _start -o expected start.o sum.o)
run("${CMAKE_COMMAND}" -E compare_files sum-ia64 expected)

run("${PATHCC}" -r start.o sum.o -o combined.o)
run("${IA64_LD}" -m elf64_ia64 -r -o expected.o start.o sum.o)
run("${CMAKE_COMMAND}" -E compare_files combined.o expected.o)
run("${PATHCC}" -nostdlib combined.o -o combined-ia64)

foreach(executable sum-ia64 combined-ia64)
    file(READ "${probe}/${executable}" ident LIMIT 7 HEX)
    file(READ "${probe}/${executable}" type_machine OFFSET 16 LIMIT 4 HEX)
    file(READ "${probe}/${executable}" entry OFFSET 24 LIMIT 8 HEX)
    if(NOT ident STREQUAL "7f454c46020101" OR
       NOT type_machine STREQUAL "02003200" OR entry STREQUAL "0000000000000000")
        message(FATAL_ERROR "${executable} has an unexpected IA-64 executable header")
    endif()
endforeach()
