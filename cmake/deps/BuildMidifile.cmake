# Builds the vendored third_party/midifile submodule (craigsapp/midifile) as a static, -fPIC
# archive from its library sources. Run by the BUILD command of the midifile dependency
# (SoundLibs.cmake).
#
# Its own CMakeLists.txt is not used: BUILD_MIDILIBRARY_ONLY still builds midi2beep (and the
# humextra tools when humdrum.h exists) and installs the library into this project's prefix.
# Options.cpp belongs to the command line tools only.

set(_MIDIFILE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/midifile")

if(NOT EXISTS "${_MIDIFILE_DIR}/src/MidiFile.cpp")
  message(FATAL_ERROR "third_party/midifile is empty - run 'git submodule update --init third_party/midifile' first")
endif()

# the submodule is never edited: its library sources are copied to the build
# tree and patches/midifile-*.patch applied there (redone when a patch changes)
set(_MIDIFILE_PATCHED "${CMAKE_CURRENT_BINARY_DIR}/third_party/midifile-patched")
file(GLOB _MIDIFILE_PATCHES "${CMAKE_CURRENT_SOURCE_DIR}/patches/midifile-*.patch")
list(SORT _MIDIFILE_PATCHES)
set(_midifile_stamp "")

foreach(_p ${_MIDIFILE_PATCHES})
  file(SHA1 "${_p}" _h)
  string(APPEND _midifile_stamp "${_h}\n")
endforeach()

set(_midifile_old "")

if(EXISTS "${_MIDIFILE_PATCHED}/.patched")
  file(READ "${_MIDIFILE_PATCHED}/.patched" _midifile_old)
endif()

if(NOT _midifile_old STREQUAL _midifile_stamp)
  find_program(PATCH_PROGRAM patch REQUIRED)
  file(REMOVE_RECURSE "${_MIDIFILE_PATCHED}")
  file(COPY "${_MIDIFILE_DIR}/src" "${_MIDIFILE_DIR}/include" DESTINATION "${_MIDIFILE_PATCHED}")

  foreach(_p ${_MIDIFILE_PATCHES})
    execute_process(COMMAND ${PATCH_PROGRAM} -p1 -i "${_p}" WORKING_DIRECTORY "${_MIDIFILE_PATCHED}"
                    RESULT_VARIABLE _r)
    if(_r)
      message(FATAL_ERROR "midifile: patch ${_p} does not apply")
    endif()
  endforeach()

  file(WRITE "${_MIDIFILE_PATCHED}/.patched" "${_midifile_stamp}")
endif()

add_library(midifile STATIC
  "${_MIDIFILE_PATCHED}/src/Binasc.cpp"
  "${_MIDIFILE_PATCHED}/src/MidiEvent.cpp"
  "${_MIDIFILE_PATCHED}/src/MidiEventList.cpp"
  "${_MIDIFILE_PATCHED}/src/MidiFile.cpp"
  "${_MIDIFILE_PATCHED}/src/MidiMessage.cpp")

target_include_directories(midifile PUBLIC "${_MIDIFILE_PATCHED}/include")
set_target_properties(midifile PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
target_compile_options(midifile PRIVATE -w)

set(MIDIFILE_INCLUDE_DIRS "${_MIDIFILE_PATCHED}/include")
set(MIDIFILE_LIBRARIES midifile)
set(MIDIFILE_TARGETS midifile)
