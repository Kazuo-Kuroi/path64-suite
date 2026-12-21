# Alternative linkers, built with the host compiler from sources outside
# this tree and staged next to the driver, where -fuse-ld= finds them.

include(ExternalProject)
include(ProcessorCount)

ProcessorCount(linker_jobs)
if(linker_jobs EQUAL 0)
    set(linker_jobs 1)
endif()
set(PATH64_LINKER_BUILD_JOBS ${linker_jobs} CACHE STRING
    "Parallel jobs for building mold and the illumos linker")

# Sets the ExternalProject arguments for a source directory or tarball.
function(linker_source_args out name source)
    if(IS_DIRECTORY "${source}")
        set(${out} SOURCE_DIR "${source}" DOWNLOAD_COMMAND "" PARENT_SCOPE)
    elseif(EXISTS "${source}")
        set(${out} URL "${source}" DOWNLOAD_NO_PROGRESS ON PARENT_SCOPE)
    else()
        message(FATAL_ERROR "${name} source '${source}' does not exist")
    endif()
endfunction()

# Copies a built linker to the stage directory and installs it.
function(stage_linker project program as)
    set(staged "${PATH64_STAGE_DIR}/bin/${as}")
    # Always run: only the linker's own build knows whether it has changed.
    add_custom_target(${project}-stage ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${program}" "${staged}")
    add_dependencies(${project}-stage ${project})
    add_dependencies(path64-stage ${project}-stage)
    install(PROGRAMS "${staged}" DESTINATION bin)
endfunction()

if(PATH64_MOLD_SOURCE)
    linker_source_args(source_args "mold" "${PATH64_MOLD_SOURCE}")
    ExternalProject_Add(mold
        ${source_args}
        BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/mold"
        CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
                   -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
                   -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target mold
                      --parallel ${PATH64_LINKER_BUILD_JOBS}
        INSTALL_COMMAND ""
        BUILD_ALWAYS ON
        EXCLUDE_FROM_ALL ON)
    stage_linker(mold "${CMAKE_CURRENT_BINARY_DIR}/mold/mold" ld.mold)
endif()

if(PATH64_ILLUMOS_LD_SOURCE)
    find_program(PATH64_GNU_MAKE NAMES gmake make DOC "GNU make")
    if(NOT PATH64_GNU_MAKE)
        message(FATAL_ERROR "GNU make is needed to build the illumos linker")
    endif()
    linker_source_args(source_args "illumos linker" "${PATH64_ILLUMOS_LD_SOURCE}")
    ExternalProject_Add(illumos-ld
        ${source_args}
        BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/illumos-ld"
        CONFIGURE_COMMAND ""
        BUILD_COMMAND ${PATH64_GNU_MAKE} -s -j${PATH64_LINKER_BUILD_JOBS}
                      -C <SOURCE_DIR>/port O=<BINARY_DIR>
                      HOSTCC=${CMAKE_C_COMPILER}
        INSTALL_COMMAND ""
        BUILD_ALWAYS ON
        EXCLUDE_FROM_ALL ON)
    stage_linker(illumos-ld "${CMAKE_CURRENT_BINARY_DIR}/illumos-ld/ld" ld.illumos)
endif()

# Links and runs C and C++ programs with ld.bfd and the linkers built here.
set(linkers_to_check bfd)
if(PATH64_MOLD_SOURCE)
    list(APPEND linkers_to_check mold)
endif()
if(PATH64_ILLUMOS_LD_SOURCE)
    list(APPEND linkers_to_check illumos)
endif()
add_custom_target(check-linkers
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/check-linkers.sh"
            "${PATH64_STAGE_DIR}/bin" ${linkers_to_check}
    USES_TERMINAL)
add_dependencies(check-linkers path64-stage compiler-stage-CXX
    compiler-stage-libs-CXX)
