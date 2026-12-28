/* what the files of the sndobj binding share */
#ifndef SNDOBJ_COMMON_HPP
#define SNDOBJ_COMMON_HPP

#include <quickjs-compat.h>
#ifndef QUICKJS_NG
#include <cutils.h>
#endif

#include <vector>
#include <memory>
#include <type_traits>
#include <cstring>

#include "../../defines.h"
#include "../../js-utils.hpp"
#include "sndobj-fixes.hpp"

#include "SndObj.h"
#include "Table.h"
#include "HarmTable.h"
#include "HammingTable.h"
#include "EnvTable.h"
#include "TrisegTable.h"
#include "PlnTable.h"
#include "UsrHarmTable.h"
#include "NoteTable.h"

/* generators */
#include "Oscil.h"
#include "Oscili.h"
#include "PhOscili.h"
#include "Buzz.h"
#include "Rand.h"
#include "Randh.h"
#include "Randi.h"
#include "SyncGrain.h"
#include "StringFlt.h"
#include "Pluck.h"

/* effects */
#include "ADSR.h"
#include "IADSR.h"
#include "Filter.h"
#include "Reson.h"
#include "Lp.h"
#include "TpTz.h"
#include "ButtBP.h"
#include "ButtBR.h"
#include "ButtHP.h"
#include "ButtLP.h"
#include "DelayLine.h"
#include "Comb.h"
#include "Allpass.h"
#include "VDelay.h"
#include "Tap.h"
#include "Tapi.h"
#include "Loop.h"
#include "Gain.h"
#include "Mix.h"
#include "Ring.h"
#include "Balance.h"
#include "Hilb.h"
#include "Convol.h"

/* spectral(phase vocoder) */
#include "FFT.h"
#include "IFFT.h"
#include "PVA.h"
#include "PVS.h"
#include "PVMorph.h"
#include "PVMix.h"
#include "PVBlur.h"
#include "PVTransp.h"
#include "PVFilter.h"
#include "PVMask.h"
#include "SpecVoc.h"

namespace sndobjjs {

extern JSClassID js_sndobjtable_class_id;
extern JSClassID js_sndobjgenerator_class_id;

typedef std::unique_ptr<Table> SndObjTablePtr;

/* a Hilb's real/imag outputs are SndObjs its Hilb owns: wrapping one must not
 * delete it, so the pointer carries an owns flag
 * (`SndObjPtr(hilb->real, SndObjDeleter{false})`) */
struct SndObjDeleter {
  bool owns = true;

  void
  operator()(SndObj* p) const {
    if(owns)
      delete p;
  }
};

typedef std::unique_ptr<SndObj, SndObjDeleter> SndObjPtr;

enum {
  METHOD_PROCESS = 0,
  METHOD_OUTPUT,
  METHOD_BLOCK,
  METHOD_ENABLE,
  METHOD_DISABLE,
  METHOD_LEAF_BASE = 100,
};

enum {
  PROP_SR = 0,
  PROP_VECSIZE,
  PROP_ERROR,
  PROP_LEAF_BASE = 100,
};

/* ================ Family B: generators(Oscili/Buzz/Randi) ================ */

enum {
  GMETHOD_SET_FREQ = METHOD_LEAF_BASE,
  GMETHOD_SET_AMP,
  GMETHOD_SET_TABLE,
  GMETHOD_SET_PHASE,
  GMETHOD_SET_HARM,
  GMETHOD_PUSH_IN,
  GMETHOD_SET_PITCH,
  GMETHOD_SET_GRAIN_SIZE,
  GMETHOD_SET_POINTER_RATE,
  GMETHOD_SET_ENV_TABLE,
  GMETHOD_OFFSET,
  GMETHOD_RE_PLUCK,
  GMETHOD_SET_DECAY,
  GMETHOD_SET_PHASE_INPUT,
};

/* ========== Family C: effects(ADSR/Reson/Comb/Allpass/VDelay/Gain/Mixer) ========== */

enum {
  EMETHOD_SET_MAX_AMP = METHOD_LEAF_BASE,
  EMETHOD_SUSTAIN,
  EMETHOD_RELEASE,
  EMETHOD_RESTART,
  EMETHOD_SET_ADSR,
  EMETHOD_SET_DUR,
  EMETHOD_SET_FREQ,
  EMETHOD_SET_BW,
  EMETHOD_SET_GAIN,
  EMETHOD_SET_GAIN_M,
  EMETHOD_DB_TO_AMP,
  EMETHOD_SET_MAX_DELAY_TIME,
  EMETHOD_SET_DELAY_TIME,
  EMETHOD_SET_FDBGAIN,
  EMETHOD_SET_FWDGAIN,
  EMETHOD_SET_DIRGAIN,
  EMETHOD_ADD_OBJ,
  EMETHOD_DELETE_OBJ,
  EMETHOD_SET_FFT_SIZE,
  EMETHOD_SET_HOP_SIZE,
  EMETHOD_SET_WINDOW,
  EMETHOD_SET_SCALE,
  EMETHOD_SET_FREQ_MORPH,
  EMETHOD_SET_AMP_MORPH,
  EMETHOD_SET_BLUR_TIME,
  EMETHOD_SET_PITCH,
  EMETHOD_SET_MODE,
  EMETHOD_SET_AMOUNT,
  EMETHOD_SET_MASK_GAIN,
  EMETHOD_SET_SPEC_INPUT,
  EMETHOD_SET_INIT,
  EMETHOD_SET_END,
  EMETHOD_SET_LP_FREQ,
  EMETHOD_SET_XFADE,
  EMETHOD_RE_SAMPLE,
};

enum {
  EPROP_OBJ_NO = PROP_LEAF_BASE,
  EPROP_FFT_SIZE,
  EPROP_HOP_SIZE,
  EPROP_REAL,
  EPROP_IMAG,
};

extern qjsx::class_group<SndObjPtr> sndobj_inputs;
void
js_sndobj_retain(JSContext* ctx, JSValueConst self, const char* slot, JSValueConst dep);
SndObj*
js_sndobj_arg(JSContext* ctx, JSValueConst v);
Table*
js_sndobjtable_arg(JSContext* ctx, JSValueConst v);
DelayLine*
js_sndobj_delayline_arg(JSContext* ctx, JSValueConst v);
JSValue
js_sndobj_common_method(JSContext* ctx, SndObj* obj, int argc, JSValueConst argv[], int magic);
JSValue
js_sndobj_common_get(JSContext* ctx, SndObj* obj, int magic);
void
js_sndobj_common_set(JSContext* ctx, SndObj* obj, JSValueConst value, int magic);
extern JSValue sndobjgenerator_proto;

void js_sndobj_table_exports(JSContext*, JSModuleDef*);
void js_sndobj_table_init(JSContext*, JSModuleDef*);
void js_sndobj_generator_exports(JSContext*, JSModuleDef*);
void js_sndobj_generator_init(JSContext*, JSModuleDef*);
void js_sndobj_effect_exports(JSContext*, JSModuleDef*);
void js_sndobj_effect_init(JSContext*, JSModuleDef*);

} // namespace sndobjjs

#endif /* SNDOBJ_COMMON_HPP */
