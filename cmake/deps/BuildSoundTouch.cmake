# Builds the vendored third_party/soundtouch submodule as a static,
# -fPIC archive via add_subdirectory(). Run by the BUILD command of the soundtouch dependency
# (SoundLibs.cmake).


# the binding includes <soundtouch/SoundTouch.h>, the submodule keeps the headers in include/:
# a directory with a soundtouch -> include link makes that spelling work (an installed
# soundtouch has it in /usr/include, which hid this)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/include-soundtouch")
file(CREATE_LINK "${CMAKE_CURRENT_SOURCE_DIR}/third_party/soundtouch/include"
     "${CMAKE_CURRENT_BINARY_DIR}/include-soundtouch/soundtouch" SYMBOLIC)
set(SOUNDTOUCH_EXTRA_INCLUDE_DIRS "${CMAKE_CURRENT_BINARY_DIR}/include-soundtouch")

vendored_build_static_subdirectory(
  SOUNDTOUCH SUBMODULE_DIR third_party/soundtouch TARGETS SoundTouch OPTIONS
  -DSOUNDSTRETCH=OFF -DSOUNDTOUCH_DLL=OFF)
