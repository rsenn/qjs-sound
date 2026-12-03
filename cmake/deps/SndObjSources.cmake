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
