# apply-patches-skips-new-patch-sorted-early: ApplyPatches.cmake applies exactly the patches a tree lacks
#
#   cmake -DAPPLY_PATCHES=<ApplyPatches.cmake> -P <this file>     (works in the current directory)
cmake_minimum_required(VERSION 3.5)

set(dir "${CMAKE_CURRENT_BINARY_DIR}/apply-patches-test")
file(REMOVE_RECURSE "${dir}")

# a patch that turns the line `from` of <file> into `to`
function(write_patch name file from to)
  file(WRITE "${dir}/${name}.patch" "diff --git a/${file} b/${file}\n--- a/${file}\n+++ b/${file}\n@@ -1 +1 @@\n-${from}\n+${to}\n")
endfunction()

# run the script on the tree with the named patches, then compare both files
function(apply names one two)
  set(list "")
  foreach(name ${names})
    list(APPEND list "${dir}/${name}.patch")
  endforeach()
  string(REPLACE ";" "|" list "${list}")
  execute_process(COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${dir}/tree "-DPATCHES=${list}" -P "${APPLY_PATCHES}"
                  WORKING_DIRECTORY "${dir}" RESULT_VARIABLE result)
  file(READ "${dir}/tree/one" got_one)
  file(READ "${dir}/tree/two" got_two)
  if(NOT result EQUAL 0 OR NOT got_one STREQUAL "${one}\n" OR NOT got_two STREQUAL "${two}\n")
    message(FATAL_ERROR "patches ${names}: result ${result}, one=${got_one} two=${got_two}")
  endif()
endfunction()

file(WRITE "${dir}/tree/one" "a\n")
file(WRITE "${dir}/tree/two" "x\n")
write_patch(b-first one a b)
write_patch(c-second one b c)
write_patch(a-new two x y)

apply("b-first;c-second" c x)
# a new patch that sorts before the applied ones
apply("a-new;b-first;c-second" c y)
# a second run changes nothing, overlapping patches included
apply("a-new;b-first;c-second" c y)

file(REMOVE_RECURSE "${dir}")
