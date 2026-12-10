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

# Swap the arguments so a successful native run also checks their placement.
set(callee "long difference(long a, long b) { return a - b; }\n")
set(caller "long sum(long a, long b) { return difference(b, a); }\n")
file(WRITE "${probe}/call.c" "${callee}${caller}")
file(WRITE "${probe}/caller.c" "long difference(long, long);\n${caller}")
file(WRITE "${probe}/callee.c" "${callee}")
run("${PATHCC}" -O0 -nostdlib start.o call.c -o call-ia64)
run("${PATHCC}" -O2 -c caller.c -o caller.o)
run("${PATHCC}" -O2 -c callee.c -o callee.o)
run("${PATHCC}" -nostdlib start.o caller.o callee.o -o split-call-ia64)

# An alloc with sof=7 and sol=5 reserves 2 inputs, 3 locals and 2 outputs.
# Check the independently decoded first bundle as well as the call relocation.
file(READ "${probe}/caller.o" prologue OFFSET 64 LIMIT 16 HEX)
if(NOT prologue STREQUAL "01101d0a800500000002000000000400")
    message(FATAL_ERROR "The IA-64 caller has the wrong register-stack frame: ${prologue}")
endif()
file(STRINGS "${probe}/caller.o" relocation_section REGEX "^[.]rela[.]text$")
if(NOT relocation_section)
    message(FATAL_ERROR "The IA-64 caller did not emit a .rela.text section")
endif()

foreach(executable sum-ia64 combined-ia64 call-ia64 split-call-ia64)
    file(READ "${probe}/${executable}" ident LIMIT 7 HEX)
    file(READ "${probe}/${executable}" type_machine OFFSET 16 LIMIT 4 HEX)
    file(READ "${probe}/${executable}" entry OFFSET 24 LIMIT 8 HEX)
    if(NOT ident STREQUAL "7f454c46020101" OR
       NOT type_machine STREQUAL "02003200" OR entry STREQUAL "0000000000000000")
        message(FATAL_ERROR "${executable} has an unexpected IA-64 executable header")
    endif()
endforeach()


set(ENV{LC_ALL} C)
find_program(IA64_READELF NAMES readelf)
if(NOT IA64_READELF)
    message(FATAL_ERROR "GNU readelf is required to check IA-64 unwind metadata")
endif()

foreach(file caller.o call-ia64 split-call-ia64)
    execute_process(COMMAND "${IA64_READELF}" -W -l -r -u "${probe}/${file}"
        RESULT_VARIABLE status OUTPUT_VARIABLE unwind)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "readelf failed for ${file} (${status})")
    endif()
    foreach(descriptor "prologue(rlen=12)" "pfs_when(t=0)" "pfs_gr(reg=r34)"
                       "rp_when(t=4)" "rp_gr(reg=r35)" "mem_stack_f(t=10,size=16)"
                       "body(rlen=24)" "epilogue(t=4,ecount=0)")
        string(FIND "${unwind}" "${descriptor}" offset)
        if(offset EQUAL -1)
            message(FATAL_ERROR "${file} is missing unwind descriptor ${descriptor}")
        endif()
    endforeach()
    if(file STREQUAL "caller.o")
        if(NOT unwind MATCHES "[.]rela[.]IA_64[.]unwind[^\n]+3 entries" OR
           NOT unwind MATCHES "R_IA64_SEGREL64LSB[^\n]+[.]IA_64[.]unwind_info")
            message(FATAL_ERROR "${file} is missing IA-64 unwind relocations")
        endif()
    elseif(NOT unwind MATCHES "IA_64_UNWIND" OR NOT unwind MATCHES "<sum>:")
        message(FATAL_ERROR "${file} is missing the linked unwind entry for sum")
    endif()
endforeach()
