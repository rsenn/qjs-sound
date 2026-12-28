/* AudioContext and OfflineAudioContext */
#include "common.hpp"

namespace lsjs {

JSClassID js_audiocontext_class_id;

#ifndef SOUND_NO_REALTIME
std::pair<lab::AudioStreamConfig, lab::AudioStreamConfig>
get_default_device_config() {
  const auto devices = lab::AudioDevice_RtAudio::MakeAudioDeviceList();
  lab::AudioDeviceInfo outInfo, inInfo;
  for(const auto& info : devices) {
    if(info.is_default_output)
      outInfo = info;
    if(info.is_default_input)
      inInfo = info;
  }

  lab::AudioStreamConfig outputConfig;
  if(outInfo.index != -1) {
    outputConfig.device_index = outInfo.index;
    outputConfig.desired_channels = std::min(uint32_t(2), outInfo.num_output_channels);
    outputConfig.desired_samplerate = outInfo.nominal_samplerate;
  } else {
    outputConfig.device_index = 0;
    outputConfig.desired_channels = 2;
    outputConfig.desired_samplerate = 44100;
  }

  lab::AudioStreamConfig inputConfig;
  if(inInfo.index != -1) {
    inputConfig.device_index = inInfo.index;
    inputConfig.desired_channels = std::min(uint32_t(1), inInfo.num_input_channels);
    inputConfig.desired_samplerate = outputConfig.desired_samplerate;
  }
  return { inputConfig, outputConfig };
}
#endif

/* ---------- AudioContext / OfflineAudioContext ---------- */
//
// Per spec these are two separate constructors sharing a common
// BaseAudioContext interface -- AudioContext(contextOptions = {}) always
// realtime, OfflineAudioContext(numberOfChannels, length, sampleRate) (or
// the equivalent contextOptions dictionary) always offline with a fixed
// render length. Both produce objects backed by the same lab::AudioContext
// and js_audiocontext_class_id(an implementation detail: nothing JS-visible
// depends on them being different native classes), but each gets its own
// prototype so the exposed members and [Symbol.toStringTag] match spec --
// e.g. only OfflineAudioContext instances have startRendering()/length.

JSValue
js_audiocontext_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
#ifdef SOUND_NO_REALTIME
  return JS_ThrowInternalError(ctx, "AudioContext: no real-time audio on this platform");
#else
  /* contextOptions.sampleRate is honored as a best-effort request to the
     underlying device; latencyHint/sinkId are accepted(for API
     compatibility with browser code) but not implemented by this fixed
     default-RtAudio-device backend. */
  double sampleRate = 0;
  if(argc > 0 && JS_IsObject(argv[0]))
    sampleRate = qjsx::property_default(ctx, argv[0], "sampleRate", 0);

  auto ac = std::make_shared<lab::AudioContext>(/* isOffline */ false, /* autoDispatchEvents */ true);

  if(!ac)
    return JS_ThrowInternalError(ctx, "lab::AudioContext failed to initialize");

  /* RtAudio throws when the machine has no audio device; uncaught it aborts the process */
  std::shared_ptr<lab::AudioDevice_RtAudio> device;
  try {
    auto cfg = get_default_device_config();
    if(sampleRate > 0)
      cfg.second.desired_samplerate = static_cast<float>(sampleRate);
    device = std::make_shared<lab::AudioDevice_RtAudio>(cfg.first, cfg.second);
  } catch(const std::exception& e) {
    return JS_ThrowInternalError(ctx, "AudioContext: %s", e.what());
  }
  auto dest = std::make_shared<lab::AudioDestinationNode>(*ac, device);
  device->setDestinationNode(dest);
  ac->setDestinationNode(dest);

  return qjsx::wrap(ctx, new_target, js_audiocontext_class_id, ac);
#endif
}

JSValue
js_offlineaudiocontext_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  int32_t numberOfChannels = 0, length = 0;
  double sampleRate = 0;

  if(argc > 0 && JS_IsObject(argv[0])) {
    // new OfflineAudioContext({numberOfChannels, length, sampleRate})
    int r;
    if((r = qjsx::option(ctx, argv[0], "numberOfChannels", numberOfChannels)) < 0)
      return JS_EXCEPTION;
    if((r = qjsx::option(ctx, argv[0], "length", length)) < 0)
      return JS_EXCEPTION;
    if((r = qjsx::option(ctx, argv[0], "sampleRate", sampleRate)) < 0)
      return JS_EXCEPTION;
  } else {
    // new OfflineAudioContext(numberOfChannels, length, sampleRate)
    if(argc > 0)
      qjsx::value(ctx, argv[0], numberOfChannels);
    if(argc > 1)
      qjsx::value(ctx, argv[1], length);
    if(argc > 2)
      qjsx::value(ctx, argv[2], sampleRate);
  }

  if(numberOfChannels <= 0 || length <= 0 || sampleRate <= 0)
    return JS_ThrowTypeError(ctx, "OfflineAudioContext requires(numberOfChannels, length, sampleRate), all positive");

  auto ac = std::make_shared<lab::AudioContext>(/* isOffline */ true, /* autoDispatchEvents */ true);

  lab::AudioStreamConfig outCfg;
  outCfg.device_index = -1;
  outCfg.desired_channels = static_cast<uint32_t>(numberOfChannels);
  outCfg.desired_samplerate = static_cast<float>(sampleRate);
  lab::AudioStreamConfig inCfg;

  auto device = std::make_shared<lab::AudioDevice_Null>(inCfg, outCfg);
  auto dest = std::make_shared<lab::AudioDestinationNode>(*ac, device);
  device->setDestinationNode(dest);
  ac->setDestinationNode(dest);

  JSValue obj;
  if(JS_IsException(obj = qjsx::wrap<AudioContextPtr>(ctx, new_target, js_audiocontext_class_id, std::move(ac))))
    return obj;
  JS_SetPropertyStr(ctx, obj, "__offlineLength", JS_NewInt32(ctx, length));
  return obj;
}

enum {
  AC_PROP_SAMPLERATE,
  AC_PROP_DESTINATION,
  AC_PROP_LISTENER,
  AC_PROP_CURRENTTIME,
  AC_PROP_CURRENTSAMPLEFRAME,
  AC_PROP_PREDICTED_CURRENTTIME,
  AC_PROP_LENGTH,
  AC_PROP_STATE,
};

static JSValue
js_audiocontext_get(JSContext* ctx, JSValueConst this_val, int magic) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case AC_PROP_SAMPLERATE: return JS_NewFloat64(ctx, (*sac)->sampleRate());
    case AC_PROP_DESTINATION: {
      auto dest = (*sac)->destinationNode();
      if(!dest)
        return JS_NULL;
      return make_audio_node_js(ctx, js_audiodestinationnode_class_id, std::static_pointer_cast<lab::AudioNode>(dest), *sac);
    }
    case AC_PROP_LISTENER: {
      auto al = (*sac)->listener();
      JSValue ret = JS_NewObjectClass(ctx, js_audiolistener_class_id);
      auto* p = static_cast<AudioListenerPtr*>(js_mallocz(ctx, sizeof(AudioListenerPtr)));
      new(p) AudioListenerPtr(al);
      JS_SetOpaque(ret, p);
      return ret;
    }
    case AC_PROP_CURRENTTIME: return JS_NewFloat64(ctx, (*sac)->currentTime());
    case AC_PROP_CURRENTSAMPLEFRAME: return JS_NewInt64(ctx, (*sac)->currentSampleFrame());
    case AC_PROP_PREDICTED_CURRENTTIME: return JS_NewFloat64(ctx, (*sac)->predictedCurrentTime());
    case AC_PROP_STATE: {
      auto dest = (*sac)->destinationNode();
      if(!dest || !dest->device())
        return JS_NewString(ctx, "closed");
      return JS_NewString(ctx, dest->device()->isRunning() ? "running" : "suspended");
    }
    case AC_PROP_LENGTH: {
      JSValue lenv = JS_GetPropertyStr(ctx, this_val, "__offlineLength");
      int32_t length = 0;
      qjsx::value(ctx, lenv, length);
      JS_FreeValue(ctx, lenv);
      return JS_NewInt32(ctx, length);
    }
  }
  return JS_UNDEFINED;
}

/* argv[i] as an index into `count` items, 0 when absent; nonzero with a
   RangeError thrown when outside [0, count) */
int
get_index(JSContext* ctx, int argc, JSValueConst argv[], int i, int count, const char* what, int32_t& out) {
  out = 0;
  if(i < argc && !JS_IsUndefined(argv[i]) && JS_ToInt32(ctx, &out, argv[i]))
    return -1;
  if(out >= 0 && out < count)
    return 0;
  JS_ThrowRangeError(ctx, "%s index %d out of range [0, %d)", what, out, count);
  return -1;
}

static JSValue
js_audiocontext_connect(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id)))
    return JS_EXCEPTION;
  if(argc < 2)
    return JS_ThrowTypeError(ctx, "AudioContext.connect requires(destination, source)");
  JsAudioNode* src;
  if(!(src = any_audio_node(argv[1])))
    return JS_ThrowTypeError(ctx, "source must be an AudioNode");

  JsAudioNode* dst;
  if((dst = any_audio_node(argv[0]))) {
    int32_t destIdx, srcIdx;
    if(get_index(ctx, argc, argv, 2, dst->node->numberOfInputs(), "input", destIdx) ||
       get_index(ctx, argc, argv, 3, src->node->numberOfOutputs(), "output", srcIdx))
      return JS_EXCEPTION;
    (*sac)->connect(dst->node, src->node, destIdx, srcIdx);
    return JS_UNDEFINED;
  }

  JsAudioParam* dstParam;
  if((dstParam = any_audio_param(argv[0]))) {
    int32_t srcIdx;
    if(get_index(ctx, argc, argv, 3, src->node->numberOfOutputs(), "output", srcIdx))
      return JS_EXCEPTION;
    (*sac)->connectParam(dstParam->param, src->node, srcIdx);
    return JS_UNDEFINED;
  }

  return JS_ThrowTypeError(ctx, "destination must be an AudioNode or AudioParam");
}

static JSValue
js_audiocontext_decode_audio_data(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id)))
    return JS_EXCEPTION;
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "decodeAudioData requires an ArrayBuffer");

  qjsx::array_view<uint8_t> bytes;
  if(qjsx::get_bytes(ctx, argv[0], bytes))
    return JS_EXCEPTION;

  std::vector<uint8_t> data(bytes.begin(), bytes.end());
  /* nqr throws for bytes it cannot recognise; an uncaught C++ exception aborts */
  std::shared_ptr<lab::AudioBus> bus;
  try {
    bus = lab::MakeBusFromMemory(data, false);
  } catch(const std::exception&) {
  }
  if(!bus)
    return JS_ThrowInternalError(ctx, "decodeAudioData: failed to decode");

  JSValue ab = make_audio_buffer_js(ctx, bus);
  // Return a resolved Promise for browser-compat. await on a non-Promise
  // also works, so callers can use `await ctx.decodeAudioData(...)` in both
  // qjs and browsers.
  JSValue resolving[2];
  JSValue promise = JS_NewPromiseCapability(ctx, resolving);
  JS_Call(ctx, resolving[0], JS_UNDEFINED, 1, &ab);
  JS_FreeValue(ctx, resolving[0]);
  JS_FreeValue(ctx, resolving[1]);
  JS_FreeValue(ctx, ab);
  return promise;
}

static JSValue
js_audiocontext_create_buffer_from_file(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id)))
    return JS_EXCEPTION;
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "createBufferFromFile requires a path");

  const char* path;
  if(!(path = JS_ToCString(ctx, argv[0])))
    return JS_EXCEPTION;

  bool mixToMono = false;
  if(argc > 1 && qjsx::value(ctx, argv[1], mixToMono))
    return JS_EXCEPTION;

  auto bus = lab::MakeBusFromFile(path, mixToMono);
  JS_FreeCString(ctx, path);
  if(!bus)
    return JS_ThrowInternalError(ctx, "createBufferFromFile: failed to load");

  return make_audio_buffer_js(ctx, bus);
}

JSClassDef js_audiocontext_class = {
  .class_name = "AudioContext",
  .finalizer = qjsx::finalize<AudioContextPtr, js_audiocontext_class_id>,
};

// Shared BaseAudioContext-equivalent members, on both the AudioContext and
// the OfflineAudioContext prototype.
static const JSCFunctionListEntry js_baseaudiocontext_funcs[] = {
  JS_CGETSET_MAGIC_DEF("sampleRate", js_audiocontext_get, 0, AC_PROP_SAMPLERATE),
  JS_CGETSET_MAGIC_DEF("destination", js_audiocontext_get, 0, AC_PROP_DESTINATION),
  JS_CGETSET_MAGIC_DEF("destinationNode", js_audiocontext_get, 0, AC_PROP_DESTINATION),
  JS_CGETSET_MAGIC_DEF("listener", js_audiocontext_get, 0, AC_PROP_LISTENER),
  JS_CGETSET_MAGIC_DEF("currentTime", js_audiocontext_get, 0, AC_PROP_CURRENTTIME),
  JS_CGETSET_MAGIC_DEF("currentSampleFrame", js_audiocontext_get, 0, AC_PROP_CURRENTSAMPLEFRAME),
  JS_CGETSET_MAGIC_DEF("predictedCurrentTime", js_audiocontext_get, 0, AC_PROP_PREDICTED_CURRENTTIME),
  JS_CFUNC_DEF("connect", 2, js_audiocontext_connect),
  JS_CFUNC_DEF("decodeAudioData", 1, js_audiocontext_decode_audio_data),
  JS_CFUNC_DEF("createBufferFromFile", 1, js_audiocontext_create_buffer_from_file),
  JS_CGETSET_MAGIC_DEF("state", js_audiocontext_get, 0, AC_PROP_STATE),
  JS_CFUNC_MAGIC_DEF("resume", 0, js_audiocontext_lifecycle, CL_RESUME),
  JS_CFUNC_MAGIC_DEF("suspend", 0, js_audiocontext_lifecycle, CL_SUSPEND),
  JS_CFUNC_MAGIC_DEF("close", 0, js_audiocontext_lifecycle, CL_CLOSE),
  JS_CFUNC_DEF("createBuffer", 3, js_audiocontext_create_buffer),
  JS_CFUNC_MAGIC_DEF("createOscillator", 0, js_audiocontext_create_node, CN_OSCILLATOR),
  JS_CFUNC_MAGIC_DEF("createGain", 0, js_audiocontext_create_node, CN_GAIN),
  JS_CFUNC_MAGIC_DEF("createBiquadFilter", 0, js_audiocontext_create_node, CN_BIQUADFILTER),
  JS_CFUNC_DEF("createIIRFilter", 2, js_audiocontext_create_iirfilter),
  JS_CFUNC_MAGIC_DEF("createDelay", 0, js_audiocontext_create_node, CN_DELAY),
  JS_CFUNC_MAGIC_DEF("createConvolver", 0, js_audiocontext_create_node, CN_CONVOLVER),
  JS_CFUNC_MAGIC_DEF("createWaveShaper", 0, js_audiocontext_create_node, CN_WAVESHAPER),
  JS_CFUNC_MAGIC_DEF("createDynamicsCompressor", 0, js_audiocontext_create_node, CN_DYNAMICSCOMPRESSOR),
  JS_CFUNC_MAGIC_DEF("createStereoPanner", 0, js_audiocontext_create_node, CN_STEREOPANNER),
  JS_CFUNC_MAGIC_DEF("createChannelMerger", 0, js_audiocontext_create_node, CN_CHANNELMERGER),
  JS_CFUNC_MAGIC_DEF("createChannelSplitter", 0, js_audiocontext_create_node, CN_CHANNELSPLITTER),
  JS_CFUNC_MAGIC_DEF("createConstantSource", 0, js_audiocontext_create_node, CN_CONSTANTSOURCE),
  JS_CFUNC_MAGIC_DEF("createAnalyser", 0, js_audiocontext_create_node, CN_ANALYSER),
  JS_CFUNC_MAGIC_DEF("createBufferSource", 0, js_audiocontext_create_node, CN_BUFFERSOURCE),
};

class_members_fn* const js_baseaudiocontext_members = class_members<js_baseaudiocontext_funcs>;

// AudioContext-only.
static const JSCFunctionListEntry js_audiocontext_funcs[] = {
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioContext", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_audiocontext_members = class_members<js_audiocontext_funcs>;

// OfflineAudioContext-only: startRendering()/length have no meaning(and no
// spec presence) on a realtime AudioContext.
static const JSCFunctionListEntry js_offlineaudiocontext_funcs[] = {
  JS_CGETSET_MAGIC_DEF("length", js_audiocontext_get, 0, AC_PROP_LENGTH),
  JS_CFUNC_DEF("startRendering", 0, js_audiocontext_start_rendering),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "OfflineAudioContext", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_offlineaudiocontext_members = class_members<js_offlineaudiocontext_funcs>;

} // namespace lsjs
