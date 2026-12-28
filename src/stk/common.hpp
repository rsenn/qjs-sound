/* what the files of the stk binding share */
#ifndef STK_COMMON_HPP
#define STK_COMMON_HPP

#include <quickjs-compat.h>
#ifndef QUICKJS_NG
#include <cutils.h>
#endif

#include <vector>
#include <algorithm>
#include <memory>
#include <cmath>
#include <cstring>
#include <cinttypes>

#include "../../defines.h"
#include "../../js-utils.hpp"
#include "../../js-typedarray.h"
#include "Stk.h"
#include "Generator.h"
#include "Filter.h"
#include "Effect.h"
#include "FM.h"
#include "Instrmnt.h"

/* stk::Filter */
#include "BiQuad.h"
#include "DelayA.h"
#include "DelayL.h"
#include "Delay.h"
#include "Fir.h"
#include "FormSwep.h"
#include "Iir.h"
#include "OnePole.h"
#include "OneZero.h"
#include "PoleZero.h"
#include "TapDelay.h"
#include "TwoPole.h"
#include "TwoZero.h"

/* stk::Function */
#include "Function.h"
#include "Cubic.h"
#include "BowTable.h"
#include "JetTable.h"
#include "ReedTable.h"

/* stk::Generator */
#include "ADSR.h"
#include "Asymp.h"
#include "BlitSaw.h"
#include "BlitSquare.h"
#include "Blit.h"
#include "Envelope.h"
#include "Granulate.h"
#include "Modulate.h"
#include "Noise.h"
#include "SineWave.h"
#include "SingWave.h"

/* stk::Effect */
#include "Chorus.h"
#include "Echo.h"
#include "FreeVerb.h"
#include "JCRev.h"
#include "LentPitShift.h"
#include "NRev.h"
#include "PRCRev.h"
#include "PitShift.h"

/* stk::FM */
#include "BeeThree.h"
#include "FMVoices.h"
#include "HevyMetl.h"
#include "PercFlut.h"
#include "Rhodey.h"
#include "TubeBell.h"
#include "Wurley.h"

/* stk::Instr */
#include "BandedWG.h"
#include "BlowBotl.h"
#include "BlowHole.h"
#include "Bowed.h"
#include "Brass.h"
#include "Clarinet.h"
#include "Drummer.h"
#include "FM.h"
#include "Flute.h"
#include "Guitar.h"
#include "Mandolin.h"
#include "Mesh2D.h"
#include "Modal.h"
#include "Plucked.h"
#include "Modal.h"
#include "ModalBar.h"
#include "Moog.h"
#include "Recorder.h"
#include "Resonate.h"
#include "Sampler.h"
#include "Saxofony.h"
#include "Shakers.h"
#include "Simple.h"
#include "Sitar.h"
#include "StifKarp.h"
#include "Twang.h"
#include "VoicForm.h"
#include "Whistle.h"

#include "Sampler.h"
#include "Moog.h"

/* stk::IO(realtime audio/MIDI, streaming, and MIDI file support) */
#include "WvIn.h"
#include "FileWvIn.h"
#include "FileLoop.h"
#include "Voicer.h"
#include "WvOut.h"
#ifndef SOUND_NO_REALTIME
#include "RtAudio.h"
#include "RtWvIn.h"
#include "RtWvOut.h"
#include "InetWvIn.h"
#include "InetWvOut.h"
#endif
#include "MidiFileIn.h"
#ifndef SOUND_NO_REALTIME
#include "RtMidi.h"
#endif

#include <memory>

namespace stkjs {

extern JSClassID js_stkframes_class_id;
extern JSClassID js_stkfm_class_id;
extern JSClassID js_stkinstrmnt_class_id;

using stk::Stk;

typedef std::shared_ptr<stk::Stk> StkPtr;
typedef std::shared_ptr<stk::StkFrames> StkFramesPtr;

/* wasm: StkFrames.buffer is a mirror that is synced only for frames a call touches; elsewhere no-ops.
 *
 * ```c
 * frames_opaque(argv[0]); // marks argv[0]'s data as read or written by this call
 * ```
 */
#ifdef __EMSCRIPTEN__
extern "C" void qjs_mirror_hint(void*), qjs_mirror_touch(void*);
#else
static inline void qjs_mirror_hint(void*) {}
static inline void qjs_mirror_touch(void*) {}
#endif

static inline StkFramesPtr*
frames_touch(StkFramesPtr* f) {
  if(f && !(*f)->empty())
    qjs_mirror_touch(&(**f)[0]);
  return f;
}

static inline StkFramesPtr*
frames_self(JSContext* ctx, JSValueConst this_val) {
  return frames_touch(qjsx::self<StkFramesPtr>(ctx, this_val, js_stkframes_class_id));
}

static inline StkFramesPtr*
frames_opaque(JSValueConst value) {
  return frames_touch(qjsx::opaque<StkFramesPtr>(value, js_stkframes_class_id));
}
typedef std::shared_ptr<stk::Generator> StkGeneratorPtr;
typedef std::shared_ptr<stk::Filter> StkFilterPtr;
typedef std::shared_ptr<stk::Effect> StkEffectPtr;
typedef std::shared_ptr<stk::FM> StkFMPtr;
typedef std::shared_ptr<stk::Instrmnt> StkInstrmntPtr;
typedef std::shared_ptr<stk::Function> StkFunctionPtr;
typedef std::shared_ptr<stk::WvIn> StkWvInPtr;
typedef std::shared_ptr<stk::WvOut> StkWvOutPtr;
typedef std::shared_ptr<stk::Guitar> StkGuitarPtr;
typedef std::shared_ptr<stk::Twang> StkTwangPtr;

/* Stk::oStream_ is a protected static buffer that handleError() fills but
 * does not clear when it throws, so the next error message would start
 * with the text of every earlier one. */
struct StkBuffer : stk::Stk {
  static void
  clear() {
    oStream_.str(std::string());
  }
};

enum {
  PROP_SAMPLERATE = 0,
};

/* stk::Guitar is a digital waveguide string model that does NOT inherit from
 * stk::Instrmnt (its noteOn/noteOff/controlChange take a per-string argument
 * and it has no breath/pressure controls), so it gets its own class here
 * rather than joining the stkinstrmnt family. */
typedef std::shared_ptr<stk::Guitar> StkGuitarPtr;

/* stk::Twang inherits from Stk (not Instrmnt), so it gets its own class like Guitar. */
typedef std::shared_ptr<stk::Twang> StkTwangPtr;

/* options of FileWvIn/FileLoop after the file name; the defaults are stk's */
struct StkFileOpts {
  bool raw = false, normalize = true, int2float = true;
  uint32_t chunkThreshold = 1000000, chunkSize = 1024;
};

JSValue
js_stk_throw(JSContext* ctx, const std::exception& e);
JSValue
js_throw_stkerror(JSContext* ctx, stk::StkError& err);
int
js_stk_count(JSContext* ctx, JSValueConst v, uint32_t* out);
int
js_stk_channel(JSContext* ctx, JSValueConst v, uint32_t nchannels, uint32_t* out);
extern JSValue stkframes_proto;
extern JSValue stkinstrmnt_proto;
int
js_stk_file_args(JSContext* ctx, int argc, JSValueConst argv[], std::string& name, StkFileOpts& o);
void
js_stk_bind_ctor(JSContext* ctx, JSModuleDef* m, JSCFunctionMagic* fn, JSValueConst proto, const qjsx::ctor_def& def);

/* guarded: wraps a magic method dispatcher so a C++ exception thrown by
 * STK or RtMidi becomes a JS exception instead of terminating the process.
 *
 * ```c
 * JS_CFUNC_MAGIC_DEF("noteOn", 2, guarded<js_stkinstrmnt_method>, METHOD_NOTE_ON)
 * ```
 */
template <JSValue (*F)(JSContext*, JSValueConst, int, JSValueConst*, int)>
static JSValue
guarded(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int magic) {
  try {
    return F(ctx, this_val, argc, argv, magic);
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }
}

void js_stk_core_exports(JSContext*, JSModuleDef*);
void js_stk_core_init(JSContext*, JSModuleDef*);
void js_stk_frames_exports(JSContext*, JSModuleDef*);
void js_stk_frames_init(JSContext*, JSModuleDef*);
void js_stk_filter_exports(JSContext*, JSModuleDef*);
void js_stk_filter_init(JSContext*, JSModuleDef*);
void js_stk_generator_exports(JSContext*, JSModuleDef*);
void js_stk_generator_init(JSContext*, JSModuleDef*);
void js_stk_effect_exports(JSContext*, JSModuleDef*);
void js_stk_effect_init(JSContext*, JSModuleDef*);
void js_stk_fm_exports(JSContext*, JSModuleDef*);
void js_stk_fm_init(JSContext*, JSModuleDef*);
void js_stk_strings_exports(JSContext*, JSModuleDef*);
void js_stk_strings_init(JSContext*, JSModuleDef*);
void js_stk_instrmnt_exports(JSContext*, JSModuleDef*);
void js_stk_instrmnt_init(JSContext*, JSModuleDef*);
void js_stk_drums_exports(JSContext*, JSModuleDef*);
void js_stk_drums_init(JSContext*, JSModuleDef*);
void js_stk_function_exports(JSContext*, JSModuleDef*);
void js_stk_function_init(JSContext*, JSModuleDef*);
void js_stk_wvin_exports(JSContext*, JSModuleDef*);
void js_stk_wvin_init(JSContext*, JSModuleDef*);
void js_stk_fileloop_exports(JSContext*, JSModuleDef*);
void js_stk_fileloop_init(JSContext*, JSModuleDef*);
void js_stk_voicer_exports(JSContext*, JSModuleDef*);
void js_stk_voicer_init(JSContext*, JSModuleDef*);
void js_stk_wvout_exports(JSContext*, JSModuleDef*);
void js_stk_wvout_init(JSContext*, JSModuleDef*);
void js_stk_midifile_exports(JSContext*, JSModuleDef*);
void js_stk_midifile_init(JSContext*, JSModuleDef*);
void js_stk_rtmidi_exports(JSContext*, JSModuleDef*);
void js_stk_rtmidi_init(JSContext*, JSModuleDef*);
void js_stk_rtaudio_exports(JSContext*, JSModuleDef*);
void js_stk_rtaudio_init(JSContext*, JSModuleDef*);

} // namespace stkjs

#endif /* STK_COMMON_HPP */
