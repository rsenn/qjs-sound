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

add_library(midifile STATIC
  "${_MIDIFILE_DIR}/src/Binasc.cpp"
  "${_MIDIFILE_DIR}/src/MidiEvent.cpp"
  "${_MIDIFILE_DIR}/src/MidiEventList.cpp"
  "${_MIDIFILE_DIR}/src/MidiFile.cpp"
  "${_MIDIFILE_DIR}/src/MidiMessage.cpp")

target_include_directories(midifile PUBLIC "${_MIDIFILE_DIR}/include")
set_target_properties(midifile PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
target_compile_options(midifile PRIVATE -w)

set(MIDIFILE_INCLUDE_DIRS "${_MIDIFILE_DIR}/include")
set(MIDIFILE_LIBRARIES midifile)
set(MIDIFILE_TARGETS midifile)
