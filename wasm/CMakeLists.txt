# WASM build of the vendored stk and sndobj: libstk.a and libsndobj.a, no JS involved.
#
# ```sh
# emcmake cmake -B build/wasm -S wasm && cmake --build build/wasm
# ```
#
# Only the DSP classes are built; realtime and network IO (RtAudio, RtMidi, Rt*Wv*,
# sockets, threads) have no browser backend and are left out.

cmake_minimum_required(VERSION 3.19)
project(qjs-sound-wasm C CXX)

if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "configure with emcmake (or -DCMAKE_TOOLCHAIN_FILE=<emsdk>/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake)")
endif()

# Release (-O2 in every object and in the link) unless asked otherwise: the bindings and the adapter run per call in
# the live examples, and an unoptimised link is about 3x slower
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
option(WASM_STK "Build libstk.a" ON)
option(WASM_SNDOBJ "Build libsndobj.a" ON)
option(WASM_SNDFILE "Build libsndfile.a (WAV, AIFF, CAF and the other built-in formats; no FLAC, Ogg, Vorbis, Opus, MPEG)" ON)
option(WASM_SAMPLERATE "Build libsamplerate.a" ON)
option(WASM_MODULES "Also build em-sound.js/.wasm: the two bindings on the QuickJS-API adapter" OFF)

# C++ exceptions of the bindings (StkError) need this in every object and in the link
add_compile_options(-fwasm-exceptions)
add_link_options(-fwasm-exceptions)

# an applied patch of patches/ is not needed here: none of them touches a file built below
if(WASM_STK)
  set(STK_DIR ${ROOT}/third_party/stk)
  file(GLOB STK_SOURCES ${STK_DIR}/src/*.cpp)
  # RtAudio.cpp and RtMidi.cpp are built without any backend (their dummy one: no devices); RtWvIn/RtWvOut
  # are replaced by shims/ (same headers, browser bodies); the network and thread classes stay out
  list(FILTER STK_SOURCES EXCLUDE REGEX "/(RtMidi|RtWvIn|RtWvOut|InetWvIn|InetWvOut|Socket|TcpClient|TcpServer|UdpSocket|Messager)\\.cpp$")

  # RtMidi.cpp: a build-tree copy that picks the Web MIDI backend where the vendored one picks its dummy one
  find_program(PATCH patch REQUIRED)
  set(RTMIDI_COPY ${CMAKE_CURRENT_BINARY_DIR}/shims/RtMidi.cpp)
  add_custom_command(OUTPUT ${RTMIDI_COPY}
    COMMAND ${CMAKE_COMMAND} -E copy ${STK_DIR}/src/RtMidi.cpp ${RTMIDI_COPY}
    COMMAND ${PATCH} -p0 --no-backup-if-mismatch -i ${CMAKE_CURRENT_SOURCE_DIR}/shims/rtmidi-web.patch ${RTMIDI_COPY}
    DEPENDS ${STK_DIR}/src/RtMidi.cpp ${CMAKE_CURRENT_SOURCE_DIR}/shims/rtmidi-web.patch
    COMMENT "RtMidi.cpp with the Web MIDI backend")

  add_library(stk STATIC ${STK_SOURCES} ${RTMIDI_COPY} shims/RtMidiWeb.cpp shims/RtWvOut.cpp shims/RtWvIn.cpp shims/InetWvOut.cpp shims/InetWvIn.cpp)
  target_include_directories(stk PUBLIC ${STK_DIR}/include)
  target_include_directories(stk PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/shims)
  target_compile_definitions(stk PRIVATE __OS_LINUX__ __LITTLE_ENDIAN__)
  target_compile_options(stk PRIVATE -w -O2)
endif(WASM_STK)

if(WASM_SNDOBJ)
  set(SNDOBJ_DIR ${CMAKE_CURRENT_BINARY_DIR}/sndobj-patched)
  include(${ROOT}/cmake/deps/SndObjSources.cmake)
  sndobj_patched_copy(${ROOT} ${SNDOBJ_DIR})
  sndobj_sources(${SNDOBJ_DIR} SNDOBJ_SOURCES)
  add_library(sndobj STATIC ${SNDOBJ_SOURCES})
  target_include_directories(sndobj PUBLIC ${SNDOBJ_DIR}/src ${SNDOBJ_DIR}/include ${SNDOBJ_DIR}/include/rfftw)
  target_compile_options(sndobj PRIVATE -w -O2)
endif(WASM_SNDOBJ)

# libsndfile and libsamplerate from their own CMake projects. No external codecs: libFLAC, libogg, libvorbis
# and libopus are not built for wasm, and decodeAudioData covers the lossy formats in the browser.
if(WASM_SNDFILE)
  foreach(_o BUILD_PROGRAMS BUILD_EXAMPLES BUILD_TESTING BUILD_REGTEST ENABLE_EXTERNAL_LIBS ENABLE_MPEG ENABLE_CPACK
             ENABLE_PACKAGE_CONFIG INSTALL_PKGCONFIG_MODULE BUILD_SHARED_LIBS)
    set(${_o} OFF CACHE BOOL "" FORCE)
  endforeach(_o)
  add_subdirectory(${ROOT}/third_party/libsndfile ${CMAKE_CURRENT_BINARY_DIR}/libsndfile EXCLUDE_FROM_ALL)
  target_compile_options(sndfile PRIVATE -w)
endif(WASM_SNDFILE)

if(WASM_SAMPLERATE)
  foreach(_o LIBSAMPLERATE_EXAMPLES LIBSAMPLERATE_INSTALL BUILD_TESTING BUILD_SHARED_LIBS)
    set(${_o} OFF CACHE BOOL "" FORCE)
  endforeach(_o)
  add_subdirectory(${ROOT}/third_party/libsamplerate ${CMAKE_CURRENT_BINARY_DIR}/libsamplerate EXCLUDE_FROM_ALL)
  target_compile_options(samplerate PRIVATE -w)
endif(WASM_SAMPLERATE)

# ---- the bindings themselves, unmodified, on the Emscripten QuickJS-API adapter ----
#
# The adapter (emscripten-qjs-wrap.cpp, emscripten-qjs-lib.js) lives in qjs-api-wrap of
# the js-engines tree; it compiles against the fork's quickjs.h through cmake/quickjs-compat.h.
#
#   em-sound.js          web, worker, node
#   em-sound-worklet.js  web, shell: an AudioWorkletGlobalScope; the host gives the wasm bytes as Module.wasmBinary
if(WASM_MODULES)
  set(QJS_API_WRAP_DIR "$ENV{HOME}/Sources/js-engines/qjs-api-wrap" CACHE PATH "qjs-api-wrap of the js-engines tree")
  set(QJS_ROOT "$ENV{HOME}/Sources/quickjs" CACHE PATH "the fork's tree: quickjs.h")
  option(WASM_ALLOW_UNDEFINED "Leave undefined symbols to abort when called (for experiments)" OFF)

  foreach(_f emscripten-qjs-wrap.cpp emscripten-qjs-lib.js)
    if(NOT EXISTS ${QJS_API_WRAP_DIR}/${_f})
      message(FATAL_ERROR "WASM_MODULES: ${QJS_API_WRAP_DIR}/${_f} not found, set QJS_API_WRAP_DIR")
    endif()
  endforeach(_f)

  set(_inc ${ROOT}/cmake ${ROOT} ${QJS_ROOT})
  set(_objs)
  set(_libs)
  set(_list)

  # objects of one binding, per binding include set (stk and sndobj both have an ADSR.h)
  add_library(js_helpers OBJECT ${ROOT}/js-utils.c ${ROOT}/js-typedarray.c)
  target_include_directories(js_helpers PRIVATE ${_inc})

  if(WASM_SNDOBJ)
    add_library(qjs_sndobj OBJECT ${ROOT}/quickjs-sndobj.cpp)
    target_include_directories(qjs_sndobj PRIVATE ${_inc} ${SNDOBJ_DIR}/include ${SNDOBJ_DIR}/src)
    list(APPEND _objs $<TARGET_OBJECTS:qjs_sndobj>)
    list(APPEND _libs sndobj)
    string(APPEND _list "X(sndobj) ")
  endif(WASM_SNDOBJ)

  if(WASM_STK)
    add_library(qjs_stk OBJECT ${ROOT}/quickjs-stk.cpp)
    target_include_directories(qjs_stk PRIVATE ${_inc} ${STK_DIR}/include)
    target_compile_definitions(qjs_stk PRIVATE USE_STK __OS_LINUX__ __LITTLE_ENDIAN__)
    list(APPEND _objs $<TARGET_OBJECTS:qjs_stk>)
    list(APPEND _libs stk)
    string(APPEND _list "X(stk)")
  endif(WASM_STK)

  if(WASM_SNDFILE)
    add_library(qjs_sndfile OBJECT ${ROOT}/quickjs-sndfile.c)
    target_include_directories(qjs_sndfile PRIVATE ${_inc} ${ROOT}/third_party/libsndfile/include)
    list(APPEND _objs $<TARGET_OBJECTS:qjs_sndfile>)
    list(APPEND _libs sndfile)
    string(APPEND _list " X(sndfile)")
  endif(WASM_SNDFILE)

  if(WASM_SAMPLERATE)
    add_library(qjs_samplerate OBJECT ${ROOT}/quickjs-samplerate.c)
    target_include_directories(qjs_samplerate PRIVATE ${_inc} ${ROOT}/third_party/libsamplerate/include)
    list(APPEND _objs $<TARGET_OBJECTS:qjs_samplerate>)
    list(APPEND _libs samplerate)
    string(APPEND _list " X(samplerate)")
  endif(WASM_SAMPLERATE)

  add_library(qjs_wrap OBJECT ${QJS_API_WRAP_DIR}/emscripten-qjs-wrap.cpp)
  target_include_directories(qjs_wrap PRIVATE ${QJS_ROOT})
  target_compile_definitions(qjs_wrap PRIVATE "QJS_MODULE_LIST=${_list}")

  foreach(_t qjs_sndobj qjs_stk qjs_sndfile qjs_samplerate js_helpers qjs_wrap)
    if(TARGET ${_t})
      target_compile_options(${_t} PRIVATE -w)
    endif()
  endforeach(_t)

  set(_link
    -sMODULARIZE=1 -sEXPORT_NAME=createQjs -sINITIAL_MEMORY=67108864 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576
    -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPF32,HEAPF64,UTF8ToString,ccall,FS
    -sINCOMING_MODULE_JS_API=wasmBinary,print,printErr,locateFile,instantiateWasm,onAbort
    -sEXPORTED_FUNCTIONS=_malloc,_free,_qjs_load_module
    # SHELL: keeps the option and its argument together (CMake drops the repeated --js-library)
    "SHELL:--js-library ${QJS_API_WRAP_DIR}/emscripten-qjs-lib.js"
    "SHELL:--js-library ${CMAKE_CURRENT_SOURCE_DIR}/shims/qjs-audio-lib.js"
    "SHELL:--js-library ${CMAKE_CURRENT_SOURCE_DIR}/shims/qjs-midi-lib.js"
    "SHELL:--js-library ${CMAKE_CURRENT_SOURCE_DIR}/shims/qjs-net-lib.js"
    # stk loads its wavetables from here: the path stk-live-instrument.js derives from import.meta.url
    "SHELL:--embed-file ${STK_DIR}/rawwaves@/third_party/stk/rawwaves")
  if(WASM_ALLOW_UNDEFINED)
    list(APPEND _link -sERROR_ON_UNDEFINED_SYMBOLS=0 -Wl,--unresolved-symbols=ignore-all)
  endif()

  foreach(_v "" -worklet)
    add_executable(em-sound${_v} $<TARGET_OBJECTS:qjs_wrap> $<TARGET_OBJECTS:js_helpers> ${_objs})
    set_target_properties(em-sound${_v} PROPERTIES SUFFIX ".js" LINK_DEPENDS "${QJS_API_WRAP_DIR}/emscripten-qjs-lib.js;${CMAKE_CURRENT_SOURCE_DIR}/shims/qjs-audio-lib.js;${CMAKE_CURRENT_SOURCE_DIR}/shims/qjs-midi-lib.js;${CMAKE_CURRENT_SOURCE_DIR}/shims/qjs-net-lib.js")
    target_link_libraries(em-sound${_v} PRIVATE ${_libs})
    target_link_options(em-sound${_v} PRIVATE ${_link} $<IF:$<STREQUAL:"${_v}","">,-sENVIRONMENT=web$<COMMA>worker$<COMMA>node,-sENVIRONMENT=web$<COMMA>shell>)
  endforeach(_v)

  # the node tests live with the adapter (js-engines tree); they take the built .js as argument
  set(QJS_API_WRAP_TESTS "${QJS_API_WRAP_DIR}/../tests/emscripten" CACHE PATH "tests/emscripten of the js-engines tree")
  find_program(NODE node)
  if(NODE AND EXISTS ${QJS_API_WRAP_TESTS}/both.mjs)
    enable_testing()
    # the examples that need no device, run unmodified by wasm/tests/run-example.mjs
    foreach(_e sndfile-roundtrip sndobj-test stkframes-test)
      add_test(NAME wasm-example-${_e} COMMAND ${NODE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-example.mjs $<TARGET_FILE:em-sound> ${ROOT}/examples/${_e}.js)
    endforeach(_e)

    # a script that takes a file: a generated 8 kHz tone resampled to 16 kHz
    add_test(NAME wasm-example-sndfile-resample COMMAND ${NODE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-example.mjs --tone in.wav
             $<TARGET_FILE:em-sound> ${ROOT}/examples/sndfile-resample.js in.wav 16000 out.wav)
    set_tests_properties(wasm-example-sndfile-resample PROPERTIES PASS_REGULAR_EXPRESSION "-> out.wav: 16000 Hz, 4000 frames")

    # Voicer, the function tables, FileWvIn and FileLoop; the file is the generated 8 kHz tone
    add_test(NAME wasm-example-stk-voicer-test COMMAND ${NODE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-example.mjs --tone in.wav
             $<TARGET_FILE:em-sound> ${ROOT}/examples/stk-voicer-test.js in.wav)
    set_tests_properties(wasm-example-stk-voicer-test PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL ")

    # created and dropped effects must not exhaust the heap (the host GC frees them late; the heap grows)
    add_test(NAME wasm-stk-effects-loop-oom COMMAND ${NODE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-example.mjs $<TARGET_FILE:em-sound>
             ${ROOT}/tests/wasm/stk-effects-loop-oom.js)
    set_tests_properties(wasm-stk-effects-loop-oom PROPERTIES PASS_REGULAR_EXPRESSION "ok: 1500")

    # StkFrames.buffer mirrors: in sync with C both ways, and live buffers do not slow later calls
    add_test(NAME wasm-stk-frames-buffer-sync COMMAND ${NODE} ${ROOT}/tests/wasm/stk-frames-buffer-sync.mjs $<TARGET_FILE:em-sound>)

    # the lab's breeding model on the wasm stk and sndobj, as lab/breed.html runs it
    add_test(NAME wasm-lab-breeder COMMAND ${NODE} ${ROOT}/tests/lab/breeder-test.js $<TARGET_FILE:em-sound>)

    foreach(_t both:em-sound stk:em-sound sndobj:em-sound worklet:em-sound-worklet)
      string(REPLACE ":" ";" _p ${_t})
      list(GET _p 0 _n)
      list(GET _p 1 _b)
      add_test(NAME wasm-${_n} COMMAND ${NODE} --expose-gc ${QJS_API_WRAP_TESTS}/${_n}.mjs $<TARGET_FILE_DIR:${_b}>/${_b}.js)
    endforeach(_t)
  endif()
endif(WASM_MODULES)
