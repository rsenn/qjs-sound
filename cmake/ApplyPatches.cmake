# apply patches to a source tree in place, skipping the ones already applied.
#
#   cmake -DSOURCE_DIR=<dir> "-DPATCHES=<a.patch>|<b.patch>" -P ApplyPatches.cmake
#
# used as PATCH_COMMAND of ExternalProject_Add, which has no copy+stamp
# logic; a patch whose reverse applies cleanly is already in the tree.

cmake_policy(SET CMP0057 NEW) # IN_LIST

find_program(GIT git REQUIRED)

# ExternalProject writes the command unquoted into the makefile, so a ';' list would be split by the shell: PATCHES
# arrives '|' separated (a single patch passes unchanged)
string(REPLACE "|" ";" PATCHES "${PATCHES}")

# which patches are in the tree is found by reverting them in a scratch copy
# of the files they touch; patches may overlap, so passes repeat, last patch
# first, until no further one reverses cleanly
set(_scratch "${CMAKE_CURRENT_BINARY_DIR}/apply-patches-scratch")
file(REMOVE_RECURSE "${_scratch}")
file(MAKE_DIRECTORY "${_scratch}")

foreach(_patch IN LISTS PATCHES)
  file(STRINGS "${_patch}" _lines REGEX "^(---|\\+\\+\\+) [ab]/")
  foreach(_line IN LISTS _lines)
    string(REGEX REPLACE "^[^ ]+ [ab]/([^\t]+).*$" "\\1" _file "${_line}")
    if(EXISTS "${SOURCE_DIR}/${_file}" AND NOT EXISTS "${_scratch}/${_file}")
      get_filename_component(_dir "${_scratch}/${_file}" DIRECTORY)
      file(COPY "${SOURCE_DIR}/${_file}" DESTINATION "${_dir}")
    endif()
  endforeach()
endforeach()

# the scratch copy may sit inside a repository, where git apply would skip its files
set(ENV{GIT_CEILING_DIRECTORIES} "${CMAKE_CURRENT_BINARY_DIR}")

set(_missing ${PATCHES})
set(_found TRUE)
while(_found)
  set(_found FALSE)
  set(_candidates ${_missing})
  list(REVERSE _candidates)
  foreach(_patch IN LISTS _candidates)
    execute_process(COMMAND ${GIT} apply --reverse "${_patch}"
                    WORKING_DIRECTORY "${_scratch}" RESULT_VARIABLE _result
                    OUTPUT_QUIET ERROR_QUIET)
    if(_result EQUAL 0)
      list(REMOVE_ITEM _missing "${_patch}")
      set(_found TRUE)
    endif()
  endforeach()
endwhile()

file(REMOVE_RECURSE "${_scratch}")

foreach(_patch IN LISTS PATCHES)
  if(NOT _patch IN_LIST _missing)
    message(STATUS "already applied: ${_patch}")
  else()
    execute_process(COMMAND ${GIT} apply "${_patch}"
                    WORKING_DIRECTORY "${SOURCE_DIR}" RESULT_VARIABLE _result)
    if(NOT _result EQUAL 0)
      message(FATAL_ERROR "cannot apply ${_patch} to ${SOURCE_DIR}")
    endif()
    message(STATUS "applied: ${_patch}")
  endif()
endforeach()
