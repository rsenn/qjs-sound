# Builds the vendored third_party/stk submodule with ExternalProject_Add
# as a static, -fPIC libstk.a.
# Run by the BUILD command of the stk dependency (SoundLibs.cmake).
#
# Sets STK_INCLUDE_DIRS, STK_LIBRARIES, STK_TARGETS.

include(ExternalProject)

set(STK_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stk")
set(STK_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/third_party/stk")

vendored_reset_stale_external(stk "${STK_BINARY_DIR}"
  "${CMAKE_C_COMPILER}|${CMAKE_CXX_COMPILER}|${CMAKE_C_FLAGS}|${CMAKE_CXX_FLAGS}|${MODULE_COMPILE_FLAGS}")

# a cross build: the nested project needs the same toolchain file (target, sysroot, find roots)
set(STK_TOOLCHAIN_ARGS)
if(CMAKE_TOOLCHAIN_FILE)
  list(APPEND STK_TOOLCHAIN_ARGS "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_TOOLCHAIN_FILE}")
endif()
# the NDK toolchain file reads these from the command line: without them the nested project is built for the NDK default
# ABI (armeabi-v7a), not the top project's
foreach(_a ANDROID_ABI ANDROID_PLATFORM ANDROID_STL)
  if(DEFINED ${_a})
    list(APPEND STK_TOOLCHAIN_ARGS "-D${_a}:STRING=${${_a}}")
  endif(DEFINED ${_a})
endforeach(_a)

# find roots and prefix of the cross build (cfg-termux passes them on the command line, not in the toolchain file): without
# them the nested project cannot find the target's ALSA/JACK
if(CMAKE_FIND_ROOT_PATH)
  string(REPLACE ";" "|" _stk_roots "${CMAKE_FIND_ROOT_PATH}")
  list(APPEND STK_TOOLCHAIN_ARGS "-DCMAKE_FIND_ROOT_PATH:STRING=${_stk_roots}")
endif()
if(CMAKE_PREFIX_PATH)
  string(REPLACE ";" "|" _stk_prefix "${CMAKE_PREFIX_PATH}")
  list(APPEND STK_TOOLCHAIN_ARGS "-DCMAKE_PREFIX_PATH:STRING=${_stk_prefix}")
endif()

# applied in order, in place; each one is skipped when already in the tree
file(GLOB STK_PATCHES "${CMAKE_CURRENT_SOURCE_DIR}/patches/stk-*.patch")
list(SORT STK_PATCHES)
string(REPLACE ";" "|" STK_PATCHES_ARG "${STK_PATCHES}")

# no JACK on Android (its pkg-config result is a bare -ljack that cannot be linked into libstk.so)
if(CMAKE_SYSTEM_NAME STREQUAL "Android")
  list(APPEND STK_TOOLCHAIN_ARGS "-DENABLE_JACK:BOOL=OFF")
endif(CMAKE_SYSTEM_NAME STREQUAL "Android")

if(NOT SOUND_REALTIME)
  # a shared libstk does not link on these targets, and nothing uses it
  list(APPEND STK_TOOLCHAIN_ARGS "-DREALTIME:BOOL=OFF" "-DBUILD_SHARED:BOOL=OFF")
endif()

ExternalProject_Add(
  stk
  LIST_SEPARATOR |
  PATCH_COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${STK_SOURCE_DIR}
    "-DPATCHES=${STK_PATCHES_ARG}" -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyPatches.cmake
  SOURCE_DIR "${STK_SOURCE_DIR}"
  BINARY_DIR "${STK_BINARY_DIR}"
  PREFIX stk
  CMAKE_ARGS
    "-DBUILD_SHARED_LIBS:BOOL=OFF"
    "-DCMAKE_BUILD_TYPE:STRING=RelWithDebInfo"
    "-DCMAKE_VERBOSE_MAKEFILE:BOOL=OFF"
    "-DCMAKE_INSTALL_PREFIX:PATH=${STK_BINARY_DIR}/install"
    "-DCMAKE_POSITION_INDEPENDENT_CODE:BOOL=ON"
    ${STK_TOOLCHAIN_ARGS}
    "-DCMAKE_C_COMPILER:STRING=${CMAKE_C_COMPILER}"
    "-DCMAKE_CXX_COMPILER:STRING=${CMAKE_CXX_COMPILER}"
    "-DCMAKE_C_FLAGS:STRING=${CMAKE_C_FLAGS} ${MODULE_COMPILE_FLAGS}"
    "-DCMAKE_CXX_FLAGS:STRING=${CMAKE_CXX_FLAGS} ${MODULE_COMPILE_FLAGS}"
    "-DCOMPILE_PROJECTS:BOOL=OFF"
  INSTALL_COMMAND "")

add_library(libstk STATIC IMPORTED)
set_target_properties(libstk PROPERTIES IMPORTED_LOCATION "${STK_BINARY_DIR}/libstk.a")
link_directories("${STK_BINARY_DIR}")

set(STK_INCLUDE_DIRS "${STK_SOURCE_DIR}/include" "${STK_SOURCE_DIR}/src/include")
set(STK_LIBRARIES libstk)
if(CMAKE_SYSTEM_NAME MATCHES "Linux|Android")
  # RtAudio/RtMidi (ALSA + JACK backends) and Thread/Mutex are compiled
  # into libstk.a, so their runtime libraries go with it
  # full paths where find_library sees them (a cross build: the target sysroot is on no -L path), else the bare -l name;
  # bionic has no libpthread, it is part of libc
  set(_stk_syslibs asound)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Android")
    list(APPEND _stk_syslibs jack)
  endif(NOT CMAKE_SYSTEM_NAME STREQUAL "Android")
  foreach(_l ${_stk_syslibs})
    find_library(STK_SYSLIB_${_l} NAMES ${_l})
    if(STK_SYSLIB_${_l})
      list(APPEND STK_LIBRARIES "${STK_SYSLIB_${_l}}")
    else(STK_SYSLIB_${_l})
      list(APPEND STK_LIBRARIES ${_l})
    endif(STK_SYSLIB_${_l})
  endforeach(_l)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Android")
    list(APPEND STK_LIBRARIES pthread)
  endif(NOT CMAKE_SYSTEM_NAME STREQUAL "Android")
endif()
set(STK_TARGETS stk)
