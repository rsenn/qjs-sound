# Builds the vendored third_party/LabSound submodule with
# ExternalProject_Add, after applying patches/labsound-*.patch to it
# in place (cmake/ApplyPatches.cmake skips those already applied).
# Run by the BUILD command of the labsound dependency (SoundLibs.cmake).
#
# Sets LABSOUND_INCLUDE_DIRS, LABSOUND_LIBRARIES, LABSOUND_TARGETS.

include(ExternalProject)

set(LABSOUND_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound")
set(LABSOUND_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/third_party/LabSound")

# applied in order, in place; each one is skipped when already in the tree
file(GLOB LABSOUND_PATCHES "${CMAKE_CURRENT_SOURCE_DIR}/patches/labsound-*.patch")
list(SORT LABSOUND_PATCHES)
string(REPLACE ";" "|" LABSOUND_PATCHES_ARG "${LABSOUND_PATCHES}")

vendored_reset_stale_external(LabSound "${LABSOUND_BINARY_DIR}"
  "${CMAKE_C_COMPILER}|${CMAKE_CXX_COMPILER}|${CMAKE_C_FLAGS}|${CMAKE_CXX_FLAGS}|${MODULE_COMPILE_FLAGS}")

# a cross build: the nested project needs the same toolchain file (target, sysroot, find roots)
set(LABSOUND_TOOLCHAIN_ARGS)
if(CMAKE_TOOLCHAIN_FILE)
  list(APPEND LABSOUND_TOOLCHAIN_ARGS "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_TOOLCHAIN_FILE}")
endif()
# the NDK toolchain file reads these from the command line: without them the nested project is built for the NDK default
# ABI (armeabi-v7a), not the top project's
foreach(_a ANDROID_ABI ANDROID_PLATFORM ANDROID_STL)
  if(DEFINED ${_a})
    list(APPEND LABSOUND_TOOLCHAIN_ARGS "-D${_a}:STRING=${${_a}}")
  endif(DEFINED ${_a})
endforeach(_a)

# the RtAudio and miniaudio backends are targets of their own, left unbuilt.
# nyquist is one too, a static module needs it at qjsm link time
set(LABSOUND_LIBS LabSound LabSoundRtAudio)
set(LABSOUND_BUILD_ARGS)
if(NOT SOUND_REALTIME)
  set(LABSOUND_LIBS LabSound)
  set(LABSOUND_BUILD_ARGS BUILD_COMMAND ${CMAKE_COMMAND} --build ${LABSOUND_BINARY_DIR} --target LabSound nyquist)
endif()

ExternalProject_Add(
  LabSound
  SOURCE_DIR "${LABSOUND_SOURCE_DIR}"
  BINARY_DIR "${LABSOUND_BINARY_DIR}"
  PREFIX LabSound
  PATCH_COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${LABSOUND_SOURCE_DIR}
    "-DPATCHES=${LABSOUND_PATCHES_ARG}" -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyPatches.cmake
  CMAKE_ARGS
    "-DBUILD_SHARED_LIBS:BOOL=OFF"
    "-DCMAKE_BUILD_TYPE:STRING=RelWithDebInfo"
    "-DCMAKE_VERBOSE_MAKEFILE:BOOL=OFF"
    "-DCMAKE_INSTALL_PREFIX:PATH=${LABSOUND_BINARY_DIR}/install"
    "-DCMAKE_POSITION_INDEPENDENT_CODE:BOOL=ON"
    ${LABSOUND_TOOLCHAIN_ARGS}
    "-DCMAKE_C_COMPILER:STRING=${CMAKE_C_COMPILER}"
    "-DCMAKE_CXX_COMPILER:STRING=${CMAKE_CXX_COMPILER}"
    "-DCMAKE_C_FLAGS:STRING=${CMAKE_C_FLAGS} ${MODULE_COMPILE_FLAGS}"
    "-DCMAKE_CXX_FLAGS:STRING=${CMAKE_CXX_FLAGS} ${MODULE_COMPILE_FLAGS}"
  ${LABSOUND_BUILD_ARGS}
  INSTALL_COMMAND "")

foreach(_lib ${LABSOUND_LIBS})
  add_library(lib${_lib} STATIC IMPORTED GLOBAL)
  set_target_properties(lib${_lib} PROPERTIES
    IMPORTED_LOCATION "${LABSOUND_BINARY_DIR}/bin/lib${_lib}.a"
    IMPORTED_LOCATION_DEBUG "${LABSOUND_BINARY_DIR}/bin/lib${_lib}.a"
    IMPORTED_CONFIGURATIONS "RELEASE;DEBUG")
endforeach(_lib)

link_directories("${LABSOUND_BINARY_DIR}/bin" "${LABSOUND_BINARY_DIR}/third_party/libnyquist/lib")

set(LABSOUND_INCLUDE_DIRS "${LABSOUND_SOURCE_DIR}/include"
                          "${LABSOUND_SOURCE_DIR}/third_party/libnyquist/include")
# full paths where find_library sees them (a cross build: the target sysroot is on no -L path), else the bare -l name
set(_labsound_system_libs)
foreach(_l pulse pulse-simple samplerate)
  find_library(LABSOUND_SYSLIB_${_l} NAMES ${_l})
  if(LABSOUND_SYSLIB_${_l})
    list(APPEND _labsound_system_libs "${LABSOUND_SYSLIB_${_l}}")
  else(LABSOUND_SYSLIB_${_l})
    list(APPEND _labsound_system_libs ${_l})
  endif(LABSOUND_SYSLIB_${_l})
endforeach(_l)
# bionic has no libpthread, it is part of libc
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Android")
  list(APPEND _labsound_system_libs pthread)
endif(NOT CMAKE_SYSTEM_NAME STREQUAL "Android")
set(LABSOUND_LIBRARIES libLabSound libLabSoundRtAudio
    "${LABSOUND_BINARY_DIR}/third_party/libnyquist/lib/liblibnyquist.a"
    ${_labsound_system_libs})
# no sound server to link without a backend
if(NOT SOUND_REALTIME)
  set(LABSOUND_LIBRARIES libLabSound "${LABSOUND_BINARY_DIR}/third_party/libnyquist/lib/liblibnyquist.a")
endif()
set(LABSOUND_TARGETS LabSound)
