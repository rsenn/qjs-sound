project(qjs-sound C CXX)

cmake_minimum_required(VERSION 3.19)

# WASI and emscripten: no tests and no real-time audio/MIDI. add_test() is inert
# without enable_testing(); the test-* executables leave "all" at the end of this file
set(SOUND_TESTS ON)
set(SOUND_REALTIME ON)
if(EMSCRIPTEN OR CMAKE_SYSTEM_NAME MATCHES "^(WASI|Emscripten)$")
  set(SOUND_TESTS OFF)
  set(SOUND_REALTIME OFF)
else()
  enable_testing()
endif()

add_test(NAME class-coverage COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/class-coverage-test.sh)
add_test(NAME apply-patches-skips-new-patch-sorted-early
         COMMAND ${CMAKE_COMMAND} -DAPPLY_PATCHES=${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyPatches.cmake
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/apply-patches-skips-new-patch-sorted-early.cmake)

add_test(NAME check-cflag-result-cached
  COMMAND ${CMAKE_COMMAND} -S ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/check-cflag-result-cached
          -B ${CMAKE_CURRENT_BINARY_DIR}/tests/check-cflag-result-cached)

# lib/smf.js: pure JS, no module needed, so its test runs whether or not any binding is built
find_program(QJSM qjsm)
if(QJSM)
  add_test(NAME smf-lib COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/lib/smf-test.js
           WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()

# plain qjs has no TextEncoder global; smf.js takes it from the 'textcode' module
find_program(QJS qjs)
if(QJS)
  add_test(NAME smf-lib-qjs COMMAND ${QJS} -m ${CMAKE_CURRENT_SOURCE_DIR}/tests/lib/smf-test.js
           WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()

# MODULE_<name> turns a module on or off, ON (default) or OFF; it is never chosen by which
# libraries are installed. ON with a library that is neither installed nor buildable is an error.
# BUILD_<lib> says where the library comes from: AUTO (installed, else the vendored copy in
# third_party/), ON (always vendored), OFF (installed only); see cmake/deps/SoundLibs.cmake.
foreach(_m labsound stk portaudio aubio portmidi sndfile samplerate soundtouch rubberband sndobj midifile)
  string(TOUPPER "${_m}" _u)
  option(MODULE_${_u} "Build the '${_m}' module" ON)
  if(NOT MODULE_${_u} MATCHES "^(ON|OFF|TRUE|FALSE|YES|NO|1|0)$")
    message(FATAL_ERROR "MODULE_${_u}='${MODULE_${_u}}': a module is ON or OFF, AUTO does not exist")
  endif()

  # USE_<NAME>=OFF, the old switch, still drops a module
  if(DEFINED USE_${_u} AND NOT USE_${_u})
    set(MODULE_${_u} OFF)
  endif()
endforeach(_m)

# these two are nothing but real-time I/O
if(NOT SOUND_REALTIME)
  set(MODULE_PORTAUDIO OFF)
  set(MODULE_PORTMIDI OFF)
endif()

include(FindPkgConfig)
include(CheckLibraryExists)
include(CheckSymbolExists)

#add_subdirectory(stk)
#add_subdirectory(sndobj)

#[[set(_LAB_CXX_FLAGS "${_LAB_CXX_FLAGS} -fPIC -w")
set(_NQR_CXX_FLAGS "${_NQR_CXX_FLAGS} -fPIC -w")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -w")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fPIC -w")]]

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Functions.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Compat.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Checks.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/check-flags.cmake)

check_flag("-w" F_NOWARN MODULE_COMPILE_FLAGS)
check_flag("-fPIC" F_PIC MODULE_COMPILE_FLAGS)
check_flag("-fvisibility=hidden" VISIBILITY_HIDDEN MODULE_COMPILE_FLAGS)

#string(REGEX REPLACE "[\n\r;]+" " " MODULE_COMPILE_FLAGS "${MODULE_COMPILE_FLAGS}")
message("MODULE_COMPILE_FLAGS: ${MODULE_COMPILE_FLAGS}")

include(ExternalProject)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps/SoundLibs.cmake)

# sound_module(<name>)
#
# Decides whether the module <name> is built: SOUND_<NAME> is TRUE unless MODULE_<NAME> is OFF
# or its library is neither installed nor built. Resolves the library of the same name through
# Deps.cmake and leaves <NAME>_INCLUDE_DIRS, <NAME>_LIBRARIES and <name>_DEPS behind.
macro(sound_module MODULE)
  string(TOUPPER "${MODULE}" _SM_U)
  dep_module_mode(${MODULE} _SM_MODE)
  get_property(_SM_DECLARED GLOBAL PROPERTY "DEP:${MODULE}:DECLARED")
  set(SOUND_${_SM_U} FALSE)

  if(NOT "${_SM_MODE}" STREQUAL "OFF")
    set(SOUND_${_SM_U} TRUE)

    if(_SM_DECLARED)
      dep_resolve(${MODULE} SUFFIX main PIC ON)
      dep_get(${MODULE} main SOURCE _SM_SOURCE)

      if("${_SM_SOURCE}" STREQUAL "missing")
        set(SOUND_${_SM_U} FALSE)
        message(WARNING "Module '${MODULE}' skipped: its library is neither installed nor built")
      else()
        dep_include_dirs(${MODULE} main ${_SM_U}_INCLUDE_DIRS)
        dep_libraries(${MODULE} main ${_SM_U}_LIBRARIES)
        dep_link_flags(${MODULE} main _SM_FLAGS)
        dep_targets(${MODULE} main ${MODULE}_DEPS)
        list(APPEND ${_SM_U}_LIBRARIES ${_SM_FLAGS})
      endif()
    endif()
  endif()
endmacro(sound_module)

foreach(_m labsound stk portaudio aubio portmidi sndfile samplerate soundtouch rubberband sndobj midifile)
  sound_module(${_m})
endforeach(_m)

dep_summary(DEFER)

include(CheckCCompilerFlag)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/UseMultiArch.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/FindQuickJS.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/QuickJSModule.cmake)
quickjs_module_options(SHARED_DEFAULT ON STATIC_DEFAULT OFF)

# module_include_directories <name> [dirs...]
#
# Set the include directories of the shared (qjs-<name>) and static (qjs-<name>-static)
# target of a module, whichever of them BUILD_SHARED/BUILD_STATIC created. Replaces the
# directory-wide ones, so another library's same-named header (stk's ADSR.h) is not found.
function(module_include_directories NAME)
  foreach(T qjs-${NAME} qjs-${NAME}-static)
    if(TARGET ${T})
      set_target_properties(${T} PROPERTIES INCLUDE_DIRECTORIES "${QUICKJS_INCLUDE_DIR};${QUICKJS_COMPAT_INCLUDE_DIR};${ARGN}")
    endif(TARGET ${T})
  endforeach(T)
endfunction(module_include_directories)

# module_link_libraries <name> [libs...]
#
# Link libs into the shared and static target of a module.
function(module_link_libraries NAME)
  foreach(T qjs-${NAME} qjs-${NAME}-static)
    if(TARGET ${T})
      target_link_libraries(${T} PRIVATE ${ARGN})
    endif(TARGET ${T})
  endforeach(T)

  # make_module() wrote quickjs-<name>.module.cmake before these libraries were known
  if(TARGET qjs-${NAME}-static AND ARGN)
    file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/quickjs-${NAME}.module.cmake"
         "list(APPEND ${NAME}_MODULE_LIBRARIES \"${ARGN}\")\n"
         "set(${NAME}_MODULE \"\${${NAME}_MODULE_LIBRARY};\${${NAME}_MODULE_LIBRARIES}\")\n")
  endif()
endfunction(module_link_libraries)

# module_compile_definitions <name> [defs...]
function(module_compile_definitions NAME)
  foreach(T qjs-${NAME} qjs-${NAME}-static)
    if(TARGET ${T})
      target_compile_definitions(${T} PRIVATE ${ARGN})
    endif(TARGET ${T})
  endforeach(T)
endfunction(module_compile_definitions)

set(labsound_LINK_DIRECTORIES ${CMAKE_CURRENT_BINARY_DIR}/third_party/LabSound/bin
                              ${CMAKE_CURRENT_BINARY_DIR}/third_party/LabSound/third_party/libnyquist/lib)

find_quickjs()
configure_quickjs()
add_definitions(-fvisibility=hidden)

#dump(QUICKJS_INCLUDE_DIR QUICKJS_LIBRARY_DIR)
include_directories(${QUICKJS_INCLUDE_DIR})
link_directories(${QUICKJS_LIBRARY_DIR})

file(GLOB JS_HELPER_SOURCES js-utils.[ch] js-typedarray.[ch] js-runtime.[ch])

# C host, links QuickJS itself: several contexts, runtimes and threads
find_package(Threads)
add_executable(test-js-runtime tests/runtime/js-runtime-test.c js-runtime.c)
target_include_directories(test-js-runtime PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${QUICKJS_COMPAT_INCLUDE_DIR})
target_link_libraries(test-js-runtime ${QUICKJS_LIBRARY} ${CMAKE_THREAD_LIBS_INIT} ${CMAKE_DL_LIBS} m)
add_test(NAME js-runtime COMMAND test-js-runtime)

add_executable(test-class-init tests/runtime/class-init-test.cpp ${JS_HELPER_SOURCES})
target_include_directories(test-class-init PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${QUICKJS_COMPAT_INCLUDE_DIR})
target_link_libraries(test-class-init ${QUICKJS_LIBRARY} ${CMAKE_THREAD_LIBS_INIT} ${CMAKE_DL_LIBS} m)
add_test(NAME class-init COMMAND test-class-init)

if(SOUND_STK)
  if(LINUX OR ANDROID)
    add_definitions(-D__LINUX_ALSA__ #-D__LINUX_PULSE__
    )
  endif()

  set(stk_LIBRARIES ${STK_LIBRARIES})
  set(stk_LINK_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/third_party/stk")

  #dump(stk_LIBRARIES stk_LINK_DIRECTORIES)

  file(GLOB stk_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/stk/src/*.cpp)
  list(FILTER stk_SOURCES EXCLUDE REGEX
       "(Inet|Rt|Tcp|Udp|Messager|Thread|Mutex|Socket)")
  #list(APPEND stk_SOURCES quickjs-stk.cpp)

  #dump(stk_SOURCES)

  add_definitions(-DUSE_STK)

  file(GLOB STK_BINDING_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/stk/*.cpp)
  if(NOT SOUND_REALTIME)
    list(FILTER STK_BINDING_SOURCES EXCLUDE REGEX "/(rtaudio|rtmidi|wvout)\\.cpp$")
  endif()
  make_module(stk quickjs-stk.cpp ${STK_BINDING_SOURCES} ${JS_HELPER_SOURCES})
  if(NOT SOUND_REALTIME)
    module_compile_definitions(stk SOUND_NO_REALTIME)
  endif()

  include_directories(${STK_INCLUDE_DIRS})
  module_include_directories(stk ${STK_INCLUDE_DIRS})

  # only the vendored copy carries the patches
  dep_get(stk main SOURCE _stk_source)
  if("${_stk_source}" STREQUAL "built")
    foreach(_t stk-fileread-wav-frames-rounded-down stk-filewvin-size-uninitialized
               stk-bowtable-frames-tick-ignores-output-limits)
      add_executable(test-${_t} tests/vendor/${_t}.cpp)
      target_include_directories(test-${_t} PRIVATE ${STK_INCLUDE_DIRS})
      target_link_libraries(test-${_t} PRIVATE ${STK_LIBRARIES})
      add_dependencies(test-${_t} stk)
      add_test(NAME ${_t} COMMAND test-${_t} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    endforeach()
  endif()

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME stk-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/stk-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(stk-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME stk-rtmidi-errors-thrown-as-typeerror
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/stk-rtmidi-errors-thrown-as-typeerror.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(stk-rtmidi-errors-thrown-as-typeerror PROPERTIES TIMEOUT 60
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR};ALSA_CONFIG_PATH=/dev/null")
    add_test(NAME stk-guitar-tick-nan
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/stk-guitar-tick-nan.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(stk-guitar-tick-nan PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME stk-instrument-memory-grows-per-instance
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/stk-instrument-memory-grows-per-instance.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(stk-instrument-memory-grows-per-instance PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; stk binding tests will be skipped")
  endif()
endif(SOUND_STK)

if(SOUND_AUBIO)
  set(aubio_LIBRARIES ${AUBIO_LIBRARIES})

  file(GLOB AUBIO_BINDING_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/aubio/*.c)
  make_module(aubio quickjs-aubio.c ${AUBIO_BINDING_SOURCES} ${JS_HELPER_SOURCES})

  include_directories(${AUBIO_INCLUDE_DIRS})
  module_include_directories(aubio ${AUBIO_INCLUDE_DIRS})

  # only the vendored copy carries the patch
  dep_get(aubio main SOURCE _aubio_source)
  if("${_aubio_source}" STREQUAL "built")
    add_executable(test-aubio-pitch-confidence tests/vendor/aubio-pitch-confidence-reads-zero.cpp)
    target_include_directories(test-aubio-pitch-confidence PRIVATE ${AUBIO_INCLUDE_DIRS})
    target_link_libraries(test-aubio-pitch-confidence PRIVATE ${AUBIO_LIBRARIES})
    add_test(NAME aubio-pitch-confidence-reads-zero COMMAND test-aubio-pitch-confidence)
  endif()

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME aubio-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/aubio-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(aubio-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME aubio-runtime-workers
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/runtime-workers.js aubio
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(aubio-runtime-workers PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME aubio-tempo-exported
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/aubio-tempo-exported.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(aubio-tempo-exported PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; aubio binding tests will be skipped")
  endif()
endif(SOUND_AUBIO)

if(SOUND_LABSOUND)
  #[[file(
    GLOB
    labsound_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/src/extended/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/src/backends/RtAudio/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/src/backends/miniaudio/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/src/internal/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/src/internal/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/src/core/*.cpp)]]

  set(labsound_LIBRARIES ${LABSOUND_LIBRARIES})

  file(GLOB LABSOUND_BINDING_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/labsound/*.cpp)
  # no wasm exceptions: see wasi-cxa-abort.c
  if(CMAKE_SYSTEM_NAME STREQUAL "WASI")
    list(APPEND LABSOUND_BINDING_SOURCES wasi-cxa-abort.c)
  endif()

  make_module(labsound quickjs-labsound.cpp ${LABSOUND_BINDING_SOURCES}
              ${JS_HELPER_SOURCES})
  if(NOT SOUND_REALTIME)
    module_compile_definitions(labsound SOUND_NO_REALTIME)
  endif()

  include_directories(${LABSOUND_INCLUDE_DIRS})
  module_include_directories(labsound ${LABSOUND_INCLUDE_DIRS})

  # the engine tests run against the patched vendored tree only
  dep_get(labsound main SOURCE _labsound_source)
  if("${_labsound_source}" STREQUAL "built")
    add_executable(test-labsound-disconnect-deferred
      tests/vendor/labsound-disconnect-deferred.cpp)
    target_link_libraries(test-labsound-disconnect-deferred PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-disconnect-deferred PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-disconnect-deferred LabSound)
    add_test(NAME labsound-disconnect-deferred
             COMMAND test-labsound-disconnect-deferred)

    add_executable(test-labsound-scheduler-epoch
      tests/vendor/labsound-scheduler-epoch.cpp)
    target_link_libraries(test-labsound-scheduler-epoch PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-scheduler-epoch PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-scheduler-epoch LabSound)
    add_test(NAME labsound-scheduler-epoch
             COMMAND test-labsound-scheduler-epoch)

    add_executable(test-labsound-compressor-channel-assert
      tests/vendor/labsound-compressor-channel-assert.cpp)
    target_link_libraries(test-labsound-compressor-channel-assert PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-compressor-channel-assert PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-compressor-channel-assert LabSound)
    add_test(NAME labsound-compressor-channel-assert
             COMMAND test-labsound-compressor-channel-assert)

    add_executable(test-labsound-analyser-maxdecibels-takes-min
      tests/vendor/labsound-analyser-maxdecibels-takes-min.cpp)
    target_link_libraries(test-labsound-analyser-maxdecibels-takes-min PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-analyser-maxdecibels-takes-min PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-analyser-maxdecibels-takes-min LabSound)
    add_test(NAME labsound-analyser-maxdecibels-takes-min
             COMMAND test-labsound-analyser-maxdecibels-takes-min)

    add_executable(test-labsound-stopped-source-stuck-stopping
      tests/vendor/labsound-stopped-source-stuck-stopping.cpp)
    target_link_libraries(test-labsound-stopped-source-stuck-stopping PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-stopped-source-stuck-stopping PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-stopped-source-stuck-stopping LabSound)
    add_test(NAME labsound-stopped-source-stuck-stopping
             COMMAND test-labsound-stopped-source-stuck-stopping)

    add_executable(test-labsound-sampled-source-stays-playing-after-end
      tests/vendor/labsound-sampled-source-stays-playing-after-end.cpp)
    target_link_libraries(test-labsound-sampled-source-stays-playing-after-end PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-sampled-source-stays-playing-after-end PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-sampled-source-stays-playing-after-end LabSound)
    add_test(NAME labsound-sampled-source-stays-playing-after-end
             COMMAND test-labsound-sampled-source-stays-playing-after-end)

    add_executable(test-labsound-loop-channel-count-pingpong
      tests/vendor/labsound-loop-channel-count-pingpong.cpp)
    target_link_libraries(test-labsound-loop-channel-count-pingpong PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-loop-channel-count-pingpong PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-loop-channel-count-pingpong LabSound)
    add_test(NAME labsound-loop-channel-count-pingpong
             COMMAND test-labsound-loop-channel-count-pingpong)

    add_executable(test-labsound-functionnode-offline-silent
      tests/vendor/labsound-functionnode-offline-silent.cpp)
    target_link_libraries(test-labsound-functionnode-offline-silent PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-functionnode-offline-silent PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-functionnode-offline-silent LabSound)
    add_test(NAME labsound-functionnode-offline-silent
             COMMAND test-labsound-functionnode-offline-silent)

    add_executable(test-labsound-waveshaper-oversample-stale-sample
      tests/vendor/labsound-waveshaper-oversample-stale-sample.cpp)
    target_link_libraries(test-labsound-waveshaper-oversample-stale-sample PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-waveshaper-oversample-stale-sample PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-waveshaper-oversample-stale-sample LabSound)
    add_test(NAME labsound-waveshaper-oversample-stale-sample
             COMMAND test-labsound-waveshaper-oversample-stale-sample)

    add_executable(test-labsound-waveshaper-curve-not-interpolated
      tests/vendor/labsound-waveshaper-curve-not-interpolated.cpp)
    target_link_libraries(test-labsound-waveshaper-curve-not-interpolated PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-waveshaper-curve-not-interpolated PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-waveshaper-curve-not-interpolated LabSound)
    add_test(NAME labsound-waveshaper-curve-not-interpolated
             COMMAND test-labsound-waveshaper-curve-not-interpolated)

    add_executable(test-labsound-param-settarget-restarts-from-default
      tests/vendor/labsound-param-settarget-restarts-from-default.cpp)
    target_link_libraries(test-labsound-param-settarget-restarts-from-default PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-param-settarget-restarts-from-default PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-param-settarget-restarts-from-default LabSound)
    add_test(NAME labsound-param-settarget-restarts-from-default
             COMMAND test-labsound-param-settarget-restarts-from-default)

    add_executable(test-labsound-scheduler-first-quantum-skipped
      tests/vendor/labsound-scheduler-first-quantum-skipped.cpp)
    target_link_libraries(test-labsound-scheduler-first-quantum-skipped PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-scheduler-first-quantum-skipped PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-scheduler-first-quantum-skipped LabSound)
    add_test(NAME labsound-scheduler-first-quantum-skipped
             COMMAND test-labsound-scheduler-first-quantum-skipped)

    add_executable(test-labsound-scheduler-declick-envelope
      tests/vendor/labsound-scheduler-declick-envelope.cpp)
    target_link_libraries(test-labsound-scheduler-declick-envelope PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-scheduler-declick-envelope PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-scheduler-declick-envelope LabSound)
    add_test(NAME labsound-scheduler-declick-envelope
             COMMAND test-labsound-scheduler-declick-envelope)

    add_executable(test-labsound-sampling-info-frame-off-by-one
      tests/vendor/labsound-sampling-info-frame-off-by-one.cpp)
    target_link_libraries(test-labsound-sampling-info-frame-off-by-one PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-sampling-info-frame-off-by-one PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-sampling-info-frame-off-by-one LabSound)
    add_test(NAME labsound-sampling-info-frame-off-by-one
             COMMAND test-labsound-sampling-info-frame-off-by-one)

    add_executable(test-labsound-oscillator-frequency-dezippered
      tests/vendor/labsound-oscillator-frequency-dezippered.cpp)
    target_link_libraries(test-labsound-oscillator-frequency-dezippered PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-oscillator-frequency-dezippered PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-oscillator-frequency-dezippered LabSound)
    add_test(NAME labsound-oscillator-frequency-dezippered
             COMMAND test-labsound-oscillator-frequency-dezippered)

    add_executable(test-labsound-oscillator-naive-basic-waveforms
      tests/vendor/labsound-oscillator-naive-basic-waveforms.cpp)
    target_link_libraries(test-labsound-oscillator-naive-basic-waveforms PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-oscillator-naive-basic-waveforms PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-oscillator-naive-basic-waveforms LabSound)
    add_test(NAME labsound-oscillator-naive-basic-waveforms
             COMMAND test-labsound-oscillator-naive-basic-waveforms)

    add_executable(test-labsound-delay-loop-sampled-source-channels
      tests/vendor/labsound-delay-loop-sampled-source-channels.cpp)
    target_link_libraries(test-labsound-delay-loop-sampled-source-channels PRIVATE ${labsound_LIBRARIES})
    target_include_directories(test-labsound-delay-loop-sampled-source-channels PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/LabSound/third_party/libnyquist/include")
    add_dependencies(test-labsound-delay-loop-sampled-source-channels LabSound)
    add_test(NAME labsound-delay-loop-sampled-source-channels
             COMMAND test-labsound-delay-loop-sampled-source-channels)
  endif()

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME labsound-runtime-workers
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/runtime-workers.js labsound
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-runtime-workers PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME labsound-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/labsound-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME labsound-waveshapernode-offline-silent
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/labsound-waveshapernode-offline-silent.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-waveshapernode-offline-silent PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME labsound-offline-suspend-after-render
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/labsound-offline-suspend-after-render.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-offline-suspend-after-render PROPERTIES TIMEOUT 60
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME labsound-decodeaudiodata-undecodable
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/labsound-decodeaudiodata-undecodable.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-decodeaudiodata-undecodable PROPERTIES TIMEOUT 60
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME labsound-offline-param-and-convolver
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/labsound-offline-param-and-convolver.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-offline-param-and-convolver PROPERTIES TIMEOUT 60
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME labsound-absource-loop-accessor
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/labsound-absource-loop-accessor.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-absource-loop-accessor PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME labsound-analyser-fftsize-validation
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/labsound-analyser-fftsize-validation.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-analyser-fftsize-validation PROPERTIES TIMEOUT 60
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME labsound-ended-source-nodes-released
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/labsound-ended-source-nodes-released.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(labsound-ended-source-nodes-released PROPERTIES TIMEOUT 60
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME lab-evolve
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/lab/evolve-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(lab-evolve PROPERTIES TIMEOUT 300
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME lab-graph
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/lab/graph-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(lab-graph PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME lab-breeder
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/lab/breeder-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(lab-breeder PROPERTIES TIMEOUT 300
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME lab-shell
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/lab/shell-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(lab-shell PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME portaudio-pastream-reopen-after-close
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/portaudio-pastream-reopen-after-close.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(portaudio-pastream-reopen-after-close PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME portaudio-pastream-getters
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/portaudio-pastream-getters.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(portaudio-pastream-getters PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME portaudio-pastream-buffer-format
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/portaudio-pastream-buffer-format.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(portaudio-pastream-buffer-format PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; binding tests will be skipped")
  endif()
endif(SOUND_LABSOUND)

if(SOUND_PORTAUDIO)
  file(GLOB PORTAUDIO_BINDING_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/portaudio/*.c)
  make_module(portaudio quickjs-portaudio.c ${PORTAUDIO_BINDING_SOURCES} ${JS_HELPER_SOURCES})

  # check_symbol_exists (a header check) rather than check_library_exists
  # (a compiled-library check): the latter needs an already-built library
  # file/name it can hand the linker, which doesn't exist yet at configure
  # time when BUILD_PORTAUDIO is ON (PORTAUDIO_LIBRARIES is
  # just the not-yet-built CMake target name `portaudio` in that case) -
  # confirmed by testing BUILD_PORTAUDIO=ON, which silently
  # left HAVE_GETSTREAMHOSTAPITYPE unset under the old check even though
  # the vendored PortAudio (19.7) does export the symbol.
  set(CMAKE_REQUIRED_INCLUDES "${PORTAUDIO_INCLUDE_DIRS}")
  check_symbol_exists(Pa_GetStreamHostApiType "portaudio.h"
                      HAVE_GETSTREAMHOSTAPITYPE)
  unset(CMAKE_REQUIRED_INCLUDES)

  if(HAVE_GETSTREAMHOSTAPITYPE)
    module_compile_definitions(portaudio HAVE_GETSTREAMHOSTAPITYPE=1)
  endif(HAVE_GETSTREAMHOSTAPITYPE)

  module_include_directories(portaudio ${PORTAUDIO_INCLUDE_DIRS})
  module_link_libraries(portaudio ${PORTAUDIO_LIBRARIES})

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME portaudio-devices-before-initialize
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/portaudio-devices-before-initialize.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(portaudio-devices-before-initialize PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME portaudio-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/portaudio-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(portaudio-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME portaudio-runtime-workers
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/runtime-workers.js portaudio
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(portaudio-runtime-workers PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; portaudio binding tests will be skipped")
  endif()
endif(SOUND_PORTAUDIO)

if(SOUND_PORTMIDI)
  file(GLOB PORTMIDI_BINDING_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/portmidi/*.c)
  make_module(portmidi quickjs-portmidi.c ${PORTMIDI_BINDING_SOURCES} ${JS_HELPER_SOURCES})

  module_include_directories(portmidi ${PORTMIDI_INCLUDE_DIRS})
  module_link_libraries(portmidi ${PORTMIDI_LIBRARIES})

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME portmidi-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/portmidi-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(portmidi-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME portmidi-runtime-workers
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/runtime-workers.js portmidi
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(portmidi-runtime-workers PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; portmidi binding tests will be skipped")
  endif()
endif(SOUND_PORTMIDI)

if(SOUND_SNDFILE)
  set(sndfile_LIBRARIES ${SNDFILE_LIBRARIES})
  # js-typedarray.c is shared TypedArray/ArrayBuffer marshalling
  # code, not part of libsndfile itself - see doc/native/sndfile.md's "Shared
  # TypedArray/buffer interop" section.

  # SF_FORMAT_MPEG* exist since libsndfile 1.1 (they are enum constants: a header check, not an #ifdef)
  include(CheckSymbolExists)
  set(CMAKE_REQUIRED_INCLUDES ${SNDFILE_INCLUDE_DIRS})
  check_symbol_exists(SF_FORMAT_MPEG sndfile.h HAVE_SF_FORMAT_MPEG)
  unset(CMAKE_REQUIRED_INCLUDES)

  make_module(sndfile quickjs-sndfile.c ${JS_HELPER_SOURCES})

  include_directories(${SNDFILE_INCLUDE_DIRS})
  module_include_directories(sndfile ${SNDFILE_INCLUDE_DIRS})
  if(HAVE_SF_FORMAT_MPEG)
    target_compile_definitions(qjs-sndfile PRIVATE HAVE_SF_FORMAT_MPEG=1)
  endif()

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME sndfile-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/sndfile-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(sndfile-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME sndfile-runtime-workers
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/runtime-workers.js sndfile
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(sndfile-runtime-workers PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; sndfile binding tests will be skipped")
  endif()
endif(SOUND_SNDFILE)

if(SOUND_SAMPLERATE)
  set(samplerate_LIBRARIES ${SAMPLERATE_LIBRARIES})

  make_module(samplerate quickjs-samplerate.c ${JS_HELPER_SOURCES})

  include_directories(${SAMPLERATE_INCLUDE_DIRS})
  module_include_directories(samplerate ${SAMPLERATE_INCLUDE_DIRS})

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME samplerate-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/samplerate-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(samplerate-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME samplerate-runtime-workers
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/runtime-workers.js samplerate
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(samplerate-runtime-workers PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; samplerate binding tests will be skipped")
  endif()
endif(SOUND_SAMPLERATE)

if(SOUND_SOUNDTOUCH)
  set(soundtouch_LIBRARIES ${SOUNDTOUCH_LIBRARIES})

  make_module(soundtouch quickjs-soundtouch.cpp ${JS_HELPER_SOURCES})

  include_directories(${SOUNDTOUCH_INCLUDE_DIRS})
  module_include_directories(soundtouch ${SOUNDTOUCH_INCLUDE_DIRS})

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME soundtouch-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/soundtouch-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(soundtouch-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME soundtouch-runtime-workers
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/runtime-workers.js soundtouch
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(soundtouch-runtime-workers PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; soundtouch binding tests will be skipped")
  endif()
endif(SOUND_SOUNDTOUCH)

if(SOUND_MIDIFILE)
  set(midifile_LIBRARIES ${MIDIFILE_LIBRARIES})

  make_module(midifile quickjs-midifile.cpp ${JS_HELPER_SOURCES})

  module_include_directories(midifile ${MIDIFILE_INCLUDE_DIRS})
  module_link_libraries(midifile ${MIDIFILE_LIBRARIES})

  # the patches are in the vendored copy only
  dep_get(midifile main SOURCE _midifile_source)

  if(_midifile_source STREQUAL "built")
    foreach(_t midifile-meta-length-second-vlq-byte-0x80 midifile-write-empty-track-back-on-empty-list)
      add_executable(test-${_t} tests/vendor/${_t}.cpp)
      target_link_libraries(test-${_t} PRIVATE ${MIDIFILE_LIBRARIES})
      add_test(NAME ${_t} COMMAND test-${_t})
    endforeach()
  endif()

  if(QJSM)
    # midifile as the reader of what the native write() produces
    if(_midifile_source STREQUAL "built")
      add_executable(test-midifile-reads-native-output tests/vendor/midifile-reads-native-output.cpp)
      target_link_libraries(test-midifile-reads-native-output PRIVATE ${MIDIFILE_LIBRARIES})

      set(_midifile_out "${CMAKE_CURRENT_BINARY_DIR}/tests/midifile-output")
      file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/tests")
      add_test(NAME midifile-write-fixture
               COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/midifile-write-fixture.js ${_midifile_out}
               WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
      set_tests_properties(midifile-write-fixture PROPERTIES
        ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}" FIXTURES_SETUP midifile_output)
      add_test(NAME midifile-reads-native-output COMMAND test-midifile-reads-native-output ${_midifile_out})
      set_tests_properties(midifile-reads-native-output PROPERTIES FIXTURES_REQUIRED midifile_output)
    endif()

    add_test(NAME midifile-skeleton
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/midifile-skeleton.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(midifile-skeleton PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")

    add_test(NAME midifile-parse-input
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/midifile-parse-input.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(midifile-parse-input PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")

    foreach(_t running-status-reset end-of-track-payload cut-off-silent stray-byte-decimal garbage-offset
               tick-uint32 truncated-track-overread chunk-length-wrap smpte-unknown-rate
               write-rejects-parsed-song write-delta-uint32)
      add_test(NAME midifile-${_t}
               COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/midifile-${_t}.js
               WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
      set_tests_properties(midifile-${_t} PROPERTIES
        ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}" TIMEOUT 30)
    endforeach()

    add_test(NAME midifile-fuzz
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/midifile-fuzz.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(midifile-fuzz PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}" TIMEOUT 60)

    # the same inputs with memory checking
    find_program(VALGRIND valgrind)
    if(VALGRIND)
      add_test(NAME midifile-fuzz-valgrind
               COMMAND ${VALGRIND} -q --error-exitcode=1 --show-realloc-size-zero=no ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/midifile-fuzz.js
               WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
      set_tests_properties(midifile-fuzz-valgrind PROPERTIES
        ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}" TIMEOUT 600)
    endif()

    add_test(NAME midifile-smf
             COMMAND ${CMAKE_COMMAND} -E env SMF_BACKEND=native QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR} ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/lib/smf-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

    add_test(NAME midifile-corpus
             COMMAND ${CMAKE_COMMAND} -E env SMF_CORPUS=$ENV{SMF_CORPUS} QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR} ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/midifile-corpus.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  endif()

  # no miditool on WASI: its libc++ has no C++ exceptions to link against
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "WASI")
    # miditool: combined command-line tools as a single binary with subcommands
    # Tools requiring external humextra headers are excluded (same set as
    # third_party/midifile/CMakeLists.txt guards with HAVE_HUMDRUM_H)
    set(MIDITOOL_EXCLUDE_TOOLS henonfile mid2hum midiexcerpt peep2midi)
    # midi2beep drives the PC speaker with x86 port I/O (iopl/inb/outb)
    if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|i[3-6]86|x86)$")
      list(APPEND MIDITOOL_EXCLUDE_TOOLS midi2beep)
    endif()
    file(GLOB MIDITOOL_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/midifile/tools/*.cpp")
    set(MIDITOOL_WRAPPERS "")
    foreach(src ${MIDITOOL_SOURCES})
      get_filename_component(name ${src} NAME_WE)
      if(name IN_LIST MIDITOOL_EXCLUDE_TOOLS)
        continue()
      endif()
      list(APPEND MIDITOOL_WRAPPERS "${CMAKE_CURRENT_BINARY_DIR}/miditool_wrappers/${name}_wrapper.cpp")
    endforeach()

    # Generate wrapper sources at build time
    add_custom_command(
      OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/miditool_wrappers/miditool_dispatcher.cpp ${MIDITOOL_WRAPPERS}
      COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/miditool_wrappers
      COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/cmake/generate_miditool_wrappers.py ${CMAKE_CURRENT_BINARY_DIR}/miditool_wrappers ${MIDITOOL_EXCLUDE_TOOLS}
      WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
      DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/generate_miditool_wrappers.py ${MIDITOOL_SOURCES}
      COMMENT "Generating miditool wrappers"
    )

    # miditool target - depends on midifile library and generated wrappers
    add_executable(miditool
      ${CMAKE_CURRENT_BINARY_DIR}/miditool_wrappers/miditool_dispatcher.cpp
      ${MIDITOOL_WRAPPERS}
      ${CMAKE_CURRENT_SOURCE_DIR}/third_party/midifile/src/Options.cpp
    )
    target_include_directories(miditool PRIVATE ${MIDIFILE_INCLUDE_DIRS})
    target_link_libraries(miditool PRIVATE midifile)
    set_target_properties(miditool PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
    add_dependencies(miditool midifile)
    install(TARGETS miditool RUNTIME DESTINATION bin)
  endif()
endif(SOUND_MIDIFILE)

if(SOUND_RUBBERBAND)
  set(rubberband_LIBRARIES ${RUBBERBAND_LIBRARIES})

  make_module(rubberband quickjs-rubberband.c ${JS_HELPER_SOURCES})

  include_directories(${RUBBERBAND_INCLUDE_DIRS})
  module_include_directories(rubberband ${RUBBERBAND_INCLUDE_DIRS})

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME rubberband-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/rubberband-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(rubberband-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME rubberband-runtime-workers
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/runtime-workers.js rubberband
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(rubberband-runtime-workers PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; rubberband binding tests will be skipped")
  endif()
endif(SOUND_RUBBERBAND)

if(SOUND_SNDOBJ)
  # Only the sources of the classes this module binds (see doc/native/sndobj.md),
  # not a glob: most of third_party/sndobj/src is file/realtime/MIDI IO.
  # The phase-vocoder family (FFT, IFFT, PVA, PVS, PV*) needs the in-tree
  # rfftw (FFTW 2.1.3, third_party/sndobj/src/rfftw), compiled in below.
  set(SNDOBJ_DIR ${CMAKE_CURRENT_BINARY_DIR}/third_party/sndobj-patched)
  include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps/SndObjSources.cmake)
  sndobj_patched_copy(${CMAKE_CURRENT_SOURCE_DIR} ${SNDOBJ_DIR})
  set(SNDOBJ_SRC ${SNDOBJ_DIR}/src)
  set(SNDOBJ_INC ${SNDOBJ_DIR}/include)
  sndobj_sources(${SNDOBJ_DIR} sndobj_SOURCES)

  file(GLOB SNDOBJ_BINDING_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/sndobj/*.cpp)
  make_module(sndobj quickjs-sndobj.cpp ${SNDOBJ_BINDING_SOURCES} ${JS_HELPER_SOURCES})

  include_directories("${SNDOBJ_SRC}")
  module_include_directories(sndobj "${SNDOBJ_SRC}" "${SNDOBJ_INC}" "${SNDOBJ_INC}/rfftw")

  # one executable per patch, linked against the patched sources
  foreach(_t sndobj-hilb-imag-includes-real sndobj-convol-output-scaled-by-fftsize
             sndobj-randh-never-outputs sndobj-balance-uninitialized-delays-and-nan
             sndobj-buttbp-wrong-difference-equation sndobj-envtable-notetable-unwritten-entries
             sndobj-lp-response-ignores-frequency sndobj-pv-output-written-past-block
             sndobj-pvmask-ignores-mask-input sndobj-syncgrain-reads-past-shorter-table)
    add_executable(test-${_t} tests/vendor/${_t}.cpp ${sndobj_SOURCES})
    target_include_directories(test-${_t} PRIVATE "${SNDOBJ_SRC}" "${SNDOBJ_INC}" "${SNDOBJ_INC}/rfftw")
    add_test(NAME ${_t} COMMAND test-${_t})
  endforeach()

  find_program(QJSM qjsm)
  if(QJSM)
    add_test(NAME sndobj-test
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/sndobj-test.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(sndobj-test PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME sndobj-buzz-nan-frequency
             COMMAND ${QJSM} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/sndobj-buzz-nan-frequency.js
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(sndobj-buzz-nan-frequency PROPERTIES
      ENVIRONMENT "QUICKJS_MODULE_PATH=${CMAKE_CURRENT_BINARY_DIR}")
  else()
    message(WARNING "qjsm not found; sndobj binding tests will be skipped")
  endif()
endif(SOUND_SNDOBJ)

# BUILD_WASM: libstk.a and libsndobj.a for WebAssembly, a nested emscripten build of wasm/
# (the same as `emcmake cmake -S wasm`); needs EMSDK or emcc on PATH.
option(BUILD_WASM "Also build libstk.a and libsndobj.a for WebAssembly (wasm/)" OFF)
if(BUILD_WASM)
  find_program(EMCC emcc HINTS ENV EMSDK PATH_SUFFIXES upstream/emscripten)
  if(NOT EMCC)
    message(FATAL_ERROR "BUILD_WASM needs emcc (source emsdk_env.sh)")
  endif()
  get_filename_component(_emdir "${EMCC}" REALPATH)
  get_filename_component(_emdir "${_emdir}" DIRECTORY)
  ExternalProject_Add(wasm
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/wasm"
    BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/wasm"
    CMAKE_ARGS "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=${_emdir}/cmake/Modules/Platform/Emscripten.cmake"
    INSTALL_COMMAND "")
endif(BUILD_WASM)

# The lab shell: lab/*.js go to share/qjs-sound/lab, a launcher to bin/.
# The launcher runs `qjsm -i lab/lab.js` with the installed modules on
# QUICKJS_MODULE_PATH. STK reads its wavetables from ../third_party/stk/rawwaves
# relative to lab/ (lab/adapters.js), so they are installed at that place.
if(SOUND_LABSOUND)
  include(GNUInstallDirs)

  find_program(QJSM qjsm)

  set(QJS_SOUND_SHARE_DIR "${CMAKE_INSTALL_FULL_DATADIR}/qjs-sound")
  set(QJS_SOUND_LAB_DIR "${QJS_SOUND_SHARE_DIR}/lab")
  set(QJS_SOUND_MODULE_PATH "${QUICKJS_C_MODULE_DIR};${QUICKJS_JS_MODULE_DIR}")
  set(QJS_SOUND_QJSM "${QJSM}")

  if(NOT QJS_SOUND_QJSM)
    set(QJS_SOUND_QJSM qjsm)
  endif()

  configure_file(lab/qjs-sound-lab.in ${CMAKE_CURRENT_BINARY_DIR}/qjs-sound-lab @ONLY)

  install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/qjs-sound-lab DESTINATION "${CMAKE_INSTALL_BINDIR}")

  foreach(_opt -h --help)
    add_test(NAME lab-launcher${_opt} COMMAND sh ${CMAKE_CURRENT_BINARY_DIR}/qjs-sound-lab ${_opt})
    set_tests_properties(lab-launcher${_opt} PROPERTIES TIMEOUT 10
      PASS_REGULAR_EXPRESSION "usage: qjs-sound-lab")
  endforeach()

  file(GLOB _lab_js ${CMAKE_CURRENT_SOURCE_DIR}/lab/*.js ${CMAKE_CURRENT_SOURCE_DIR}/lab/index.html)
  install(FILES ${_lab_js} DESTINATION "${QJS_SOUND_LAB_DIR}")
  # lab/midi.js imports ../lib/smf.js
  install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/lib/smf.js DESTINATION "${QJS_SOUND_SHARE_DIR}/lib")

  if(IS_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stk/rawwaves)
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stk/rawwaves
            DESTINATION "${QJS_SOUND_SHARE_DIR}/third_party/stk")
  endif()
endif(SOUND_LABSOUND)

if(NOT SOUND_TESTS)
  get_property(_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
  foreach(_t ${_targets})
    if(_t MATCHES "^test-")
      set_target_properties(${_t} PROPERTIES EXCLUDE_FROM_ALL TRUE)
    endif()
  endforeach()
endif()
