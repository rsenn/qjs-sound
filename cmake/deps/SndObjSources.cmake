# sndobj_patched_copy(<project-root> <dir>)
#
# Copies src/ and include/ of third_party/sndobj to <dir> and applies
# patches/sndobj-*.patch there; redone when a patch changes. The submodule is
# never edited.
function(sndobj_patched_copy ROOT DIR)
  file(GLOB patches ${ROOT}/patches/sndobj-*.patch)
  list(SORT patches)
  set(stamp "")

  foreach(_p ${patches})
    file(SHA1 ${_p} _h)
    string(APPEND stamp "${_h}\n")
  endforeach()

  set(old "")

  if(EXISTS ${DIR}/.patched)
    file(READ ${DIR}/.patched old)
  endif()

  if(old STREQUAL stamp)
    return()
  endif()

  find_program(PATCH_PROGRAM patch REQUIRED)
  file(REMOVE_RECURSE ${DIR})
  file(COPY ${ROOT}/third_party/sndobj/src ${ROOT}/third_party/sndobj/include DESTINATION ${DIR})

  foreach(_p ${patches})
    execute_process(COMMAND ${PATCH_PROGRAM} -p1 -i ${_p} WORKING_DIRECTORY ${DIR} RESULT_VARIABLE _r)

    if(_r)
      message(FATAL_ERROR "sndobj: patch ${_p} does not apply")
    endif()
  endforeach()

  file(WRITE ${DIR}/.patched "${stamp}")
endfunction(sndobj_patched_copy)

# sndobj_sources(<sndobj-dir> <outvar>)
#
# Sources of the sndobj classes quickjs-sndobj.cpp binds, plus the in-tree rfftw
# (FFTW 2.1.3) the phase-vocoder family needs. Not a glob: most of src/ is file,
# realtime and MIDI IO. The rfftw sources get -w and hidden visibility.
function(sndobj_sources DIR OUT)
  set(SRC ${DIR}/src)
  set(list)

  foreach(_c SndObj HarmTable HammingTable EnvTable TrisegTable PlnTable UsrHarmTable NoteTable
             Oscil Oscili PhOscili Buzz Rand Randh Randi SyncGrain StringFlt Pluck
             ADSR IADSR Filter Reson Lp TpTz ButtBP ButtBR ButtHP ButtLP
             DelayLine Comb Allpass VDelay Tap Tapi Loop Gain Mix Ring Balance Hilb Convol
             FFT IFFT PVA PVS SpecMult SpecPolar SpecVoc SpecInterp PVMorph PVMix PVBlur PVTransp
             PVFilter PVMask)
    list(APPEND list ${SRC}/${_c}.cpp)
  endforeach(_c)

  file(GLOB RFFTW ${SRC}/rfftw/*.c)
  set_source_files_properties(${RFFTW} PROPERTIES COMPILE_FLAGS "-fvisibility=hidden -w")
  list(APPEND list ${RFFTW})
  set(${OUT} ${list} PARENT_SCOPE)
endfunction(sndobj_sources)
