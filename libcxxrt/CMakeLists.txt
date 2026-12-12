
set(CXXRT_SOURCES
    dynamic_cast.cc
    exception.cc
    guard.cc
    terminate.cc
    typeinfo.cc
    stdexcept.cc
    memory.cc
    auxhelper.cc
    libelftc_dem_gnu3.c
   )


# The C demangler is C99 code (stdbool.h).
set_property(SOURCE "${PATH64_LIBCXXRT_SOURCE}/src/libelftc_dem_gnu3.c"
             PROPERTY COMPILE_FLAGS "-std=gnu99")

if(CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")
    # The bootstrap backend cannot lower the demangler's function types.
    set_source_files_properties("${PATH64_LIBCXXRT_SOURCE}/src/libelftc_dem_gnu3.c"
        PROPERTIES PATH64_USE_SYSTEM_COMPILER TRUE)
endif()

path64_set_multitarget_sources_base_path(cxxrt-static "${PATH64_LIBCXXRT_SOURCE}/src")
path64_set_multitarget_sources(cxxrt-static COMMON ${CXXRT_SOURCES})
path64_set_multitarget_property_(cxxrt-static OUTPUT_NAME "cxxrt")
path64_set_multitarget_property_(cxxrt-static COMPILE_FLAGS "-fPIC -fexceptions")
path64_add_multitarget_library(cxxrt-static STATIC)
path64_add_multitarget_multitarget_dependencies(cxxrt-static compiler-rt-static unwind pscrt-static)
path64_add_dependencies_from_multitarget(compiler-stage-libs-CXX cxxrt-static)

path64_set_multitarget_sources_base_path(cxxrt "${PATH64_LIBCXXRT_SOURCE}/src")
path64_set_multitarget_sources(cxxrt COMMON ${CXXRT_SOURCES})
path64_set_multitarget_property_(cxxrt OUTPUT_NAME "cxxrt")
path64_set_multitarget_property_(cxxrt COMPILE_FLAGS "-fPIC -nostdlib++ -fexceptions -lpthread")
path64_set_multitarget_property_(cxxrt LINK_FLAGS "-nodefaultlibs -fbootstrap-hack")
if(CMAKE_DL_LIBS)
    path64_multitarget_link_libraries(cxxrt ${CMAKE_DL_LIBS})
endif()
path64_add_multitarget_library(cxxrt SHARED)
path64_add_multitarget_multitarget_dependencies(cxxrt compiler-rt unwind pscrt-static)
path64_add_dependencies_from_multitarget(compiler-stage-libs-CXX cxxrt)

