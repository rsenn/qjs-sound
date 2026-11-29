# apply patches to a source tree in place, skipping the ones already applied.
#
#   cmake -DSOURCE_DIR=<dir> "-DPATCHES=<a.patch>|<b.patch>" -P ApplyPatches.cmake
#
# used as PATCH_COMMAND of ExternalProject_Add, which has no copy+stamp
# logic; a patch whose reverse applies cleanly is already in the tree.

find_program(GIT git REQUIRED)

# ExternalProject writes the command unquoted into the makefile, so a ';' list would be split by the shell: PATCHES
# arrives '|' separated (a single patch passes unchanged)
string(REPLACE "|" ";" PATCHES "${PATCHES}")

# patches are applied in list order and may overlap, so an earlier one cannot be reverse-checked once a later one
# touched the same lines: everything up to the last patch whose reverse applies cleanly counts as applied
list(LENGTH PATCHES _count)
set(_last_applied -1)
set(_index ${_count})
while(_index GREATER 0 AND _last_applied LESS 0)
  math(EXPR _index "${_index} - 1")
  list(GET PATCHES ${_index} _patch)
  execute_process(COMMAND ${GIT} apply --reverse --check "${_patch}"
                  WORKING_DIRECTORY "${SOURCE_DIR}" RESULT_VARIABLE _applied
                  OUTPUT_QUIET ERROR_QUIET)
  if(_applied EQUAL 0)
    set(_last_applied ${_index})
  endif()
endwhile()

set(_index 0)
foreach(_patch IN LISTS PATCHES)
  if(_index LESS_EQUAL _last_applied)
    message(STATUS "already applied: ${_patch}")
  else()
    execute_process(COMMAND ${GIT} apply "${_patch}"
                    WORKING_DIRECTORY "${SOURCE_DIR}" RESULT_VARIABLE _result)
    if(NOT _result EQUAL 0)
      message(FATAL_ERROR "cannot apply ${_patch} to ${SOURCE_DIR}")
    endif()
    message(STATUS "applied: ${_patch}")
  endif()
  math(EXPR _index "${_index} + 1")
endforeach()
