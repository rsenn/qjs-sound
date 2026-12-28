#include <quickjs-compat.h>
#ifndef QUICKJS_NG
#include <cutils.h>
#endif
#include "defines.h"
#include "js-utils.hpp"
#include "js-iterator.hpp"
#include "LabSound/LabSound.h"
#include "LabSound/backends/AudioDevice_RtAudio.h"
#include "LabSound/core/AudioNodeOutput.h"
#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioScheduledSourceNode.h"
#include "LabSound/core/SampledAudioNode.h"
#include "LabSound/extended/AudioContextLock.h"
#include "LabSound/extended/AudioFileReader.h"
#include "LabSound/extended/NoiseNode.h"
#include "LabSound/core/AudioSetting.h"
#include "LabSound/core/DelayNode.h"
#include "LabSound/core/WaveShaperNode.h"
#include "LabSound/core/StereoPannerNode.h"
#include "LabSound/core/ChannelMergerNode.h"
#include "LabSound/core/ChannelSplitterNode.h"
#include "LabSound/core/ConvolverNode.h"
#include "LabSound/core/AnalyserNode.h"
#include "LabSound/core/DynamicsCompressorNode.h"
#include "LabSound/core/ConstantSourceNode.h"
#include "LabSound/extended/Logging.h"
#include "libnyquist/Encoders.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <cstring>
#include <utility>
#include <memory>
#include <mutex>
#include <vector>
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#define pipe(fd) _pipe(fd, 4096, 0x8000) /* binary; no O_NONBLOCK */
#else
#include <unistd.h>
#endif

using namespace qjsx;

extern int js_stk_init(JSContext* ctx, JSModuleDef* m);

static JSClassID js_audiocontext_class_id;
static JSClassID js_audiodestinationnode_class_id;
static JSClassID js_audiolistener_class_id;
static JSClassID js_audiodevice_class_id;
static JSClassID js_oscillatornode_class_id;
static JSClassID js_gainnode_class_id;
static JSClassID js_biquadfilternode_class_id;
static JSClassID js_iirfilternode_class_id;
static JSClassID js_audiobuffersourcenode_class_id;
static JSClassID js_noisenode_class_id;
static JSClassID js_delaynode_class_id;
static JSClassID js_waveshapernode_class_id;
static JSClassID js_stereopannernode_class_id;
static JSClassID js_channelsplitternode_class_id;
static JSClassID js_channelmergernode_class_id;
static JSClassID js_convolvernode_class_id;
static JSClassID js_analysernode_class_id;
static JSClassID js_dynamicscompressornode_class_id;
static JSClassID js_constantsourcenode_class_id;
static JSClassID js_audiobuffer_class_id;
static JSClassID js_audiosetting_class_id;
static JSClassID js_audioparam_class_id;

// Shared prototypes so connect/disconnect(and start/stop for scheduled
// sources) are inherited via the JS prototype chain instead of duplicated
// in every node's funcs table.
static JSValue audionode_proto;
static JSValue audionode_ctor;
static JSValue audioscheduledsourcenode_proto;
static JSValue audioscheduledsourcenode_ctor;

static JSValue audiocontext_proto, audiocontext_ctor;
static JSValue offlineaudiocontext_proto, offlineaudiocontext_ctor;
static JSValue audiodestinationnode_proto, audiodestinationnode_ctor;
static JSValue audiolistener_proto, audiolistener_ctor;
static JSValue audiodevice_proto, audiodevice_ctor;
static JSValue oscillatornode_proto, oscillatornode_ctor;
static JSValue gainnode_proto, gainnode_ctor;
static JSValue biquadfilternode_proto, biquadfilternode_ctor;
static JSValue iirfilternode_proto, iirfilternode_ctor;
static JSValue audiobuffersourcenode_proto, audiobuffersourcenode_ctor;
static JSValue noisenode_proto, noisenode_ctor;
static JSValue delaynode_proto, delaynode_ctor;
static JSValue waveshapernode_proto, waveshapernode_ctor;
static JSValue stereopannernode_proto, stereopannernode_ctor;
static JSValue channelmergernode_proto, channelmergernode_ctor;
static JSValue channelsplitternode_proto, channelsplitternode_ctor;
static JSValue convolvernode_proto, convolvernode_ctor;
static JSValue analysernode_proto, analysernode_ctor;
static JSValue dynamicscompressornode_proto, dynamicscompressornode_ctor;
static JSValue constantsourcenode_proto, constantsourcenode_ctor;
static JSValue audiobuffer_proto, audiobuffer_ctor;
static JSValue audiosetting_proto;
static JSValue audioparam_proto;

typedef std::shared_ptr<lab::AudioContext> AudioContextPtr;
typedef std::shared_ptr<lab::AudioDestinationNode> AudioDestinationNodePtr;
typedef std::shared_ptr<lab::AudioListener> AudioListenerPtr;
typedef std::shared_ptr<lab::AudioDevice> AudioDevicePtr;

struct JsAudioNode {
  std::shared_ptr<lab::AudioNode> node;
  AudioContextPtr ctx;
};

struct JsAudioParam {
  std::shared_ptr<lab::AudioParam> param;
};

struct JsAudioBuffer {
  std::shared_ptr<lab::AudioBus> bus;
};

// Shim so DelayNode.delayTime can be `delay.delayTime.value = 0.3` isomorphic
// with browsers -lab uses AudioSetting(no automation) for it, so the
// scheduling methods just collapse to immediate setFloat.
struct JsAudioSetting {
  std::shared_ptr<lab::AudioSetting> setting;
};

/* ---------- helpers ---------- */

static qjsx::class_group<JsAudioNode> audio_nodes;

/* node_class: JS class name and id of each node type node_as() accepts */
template<class T> struct node_class;

template<> struct node_class<lab::GainNode> {
  static constexpr const char* name = "GainNode";
  static constexpr JSClassID* id = &js_gainnode_class_id;
};

template<> struct node_class<lab::BiquadFilterNode> {
  static constexpr const char* name = "BiquadFilterNode";
  static constexpr JSClassID* id = &js_biquadfilternode_class_id;
};

template<> struct node_class<lab::SampledAudioNode> {
  static constexpr const char* name = "SampledAudioNode";
  static constexpr JSClassID* id = &js_audiobuffersourcenode_class_id;
};

template<> struct node_class<lab::NoiseNode> {
  static constexpr const char* name = "NoiseNode";
  static constexpr JSClassID* id = &js_noisenode_class_id;
};

template<> struct node_class<lab::DelayNode> {
  static constexpr const char* name = "DelayNode";
  static constexpr JSClassID* id = &js_delaynode_class_id;
};

template<> struct node_class<lab::IIRFilterNode> {
  static constexpr const char* name = "IIRFilterNode";
  static constexpr JSClassID* id = &js_iirfilternode_class_id;
};

template<> struct node_class<lab::WaveShaperNode> {
  static constexpr const char* name = "WaveShaperNode";
  static constexpr JSClassID* id = &js_waveshapernode_class_id;
};

template<> struct node_class<lab::StereoPannerNode> {
  static constexpr const char* name = "StereoPannerNode";
  static constexpr JSClassID* id = &js_stereopannernode_class_id;
};

template<> struct node_class<lab::ConvolverNode> {
  static constexpr const char* name = "ConvolverNode";
  static constexpr JSClassID* id = &js_convolvernode_class_id;
};

template<> struct node_class<lab::AnalyserNode> {
  static constexpr const char* name = "AnalyserNode";
  static constexpr JSClassID* id = &js_analysernode_class_id;
};

template<> struct node_class<lab::DynamicsCompressorNode> {
  static constexpr const char* name = "DynamicsCompressorNode";
  static constexpr JSClassID* id = &js_dynamicscompressornode_class_id;
};

template<> struct node_class<lab::ConstantSourceNode> {
  static constexpr const char* name = "ConstantSourceNode";
  static constexpr JSClassID* id = &js_constantsourcenode_class_id;
};

template<> struct node_class<lab::OscillatorNode> {
  static constexpr const char* name = "OscillatorNode";
  static constexpr JSClassID* id = &js_oscillatornode_class_id;
};

/* this_val's node as a T, e.g. lab::GainNode from the type of out.
 *
 *   JsAudioNode**  wrapper  optional, receives this_val's wrapper
 *
 *   returns  0, or -1 with an exception thrown
 */
template<class T>
static int
node_as(JSContext* ctx, JSValueConst this_val, std::shared_ptr<T>& out, JsAudioNode** wrapper = nullptr) {
  JsAudioNode* w;

  if(!(w = qjsx::self<JsAudioNode>(ctx, this_val, *node_class<T>::id)))
    return -1;

  if(!(out = qjsx::cast_shared<T>(ctx, w->node, node_class<T>::name)))
    return -1;

  if(wrapper)
    *wrapper = w;

  return 0;
}

static JsAudioNode*
any_audio_node(JSValueConst v) {
  return audio_nodes.get(v);
}

static JsAudioParam*
any_audio_param(JSValueConst v) {
  return qjsx::opaque<JsAudioParam>(v, js_audioparam_class_id);
}

static JSValue
make_audio_setting_js(JSContext* ctx, std::shared_ptr<lab::AudioSetting> s) {
  return qjsx::wrap_proto<JsAudioSetting>(ctx, audiosetting_proto, js_audiosetting_class_id, std::move(s));
}

// Read a 1-D float buffer from either a Float32Array or a plain Array.
static int
read_float_array(JSContext* ctx, JSValueConst val, std::vector<float>& out) {
  return qjsx::copy_array(ctx, val, out) ? -1 : 0;
}

static JSValue
make_audio_buffer_js(JSContext* ctx, std::shared_ptr<lab::AudioBus> bus) {
  return qjsx::wrap_proto<JsAudioBuffer>(ctx, audiobuffer_proto, js_audiobuffer_class_id, std::move(bus));
}

// Same recipe as RecorderNode::writeRecordingToWav(LabSound's only other
// WAV writer), generalized to write any AudioBus directly instead of an
// accumulated recording.
static bool
write_bus_to_wav(lab::AudioBus* bus, const std::string& path, bool mixToMono) {
  size_t numberOfChannels = bus->numberOfChannels();
  size_t numSamples = bus->length();
  if(!numberOfChannels || !numSamples)
    return false;

  nqr::AudioData fileData;
  if(numberOfChannels == 1) {
    fileData.samples.resize(numSamples);
    fileData.channelCount = 1;
    memcpy(fileData.samples.data(), bus->channel(0)->data(), sizeof(float) * numSamples);
  } else if(mixToMono) {
    fileData.samples.resize(numSamples);
    fileData.channelCount = 1;
    float* dst = fileData.samples.data();
    for(size_t i = 0; i < numSamples; i++) {
      dst[i] = 0;
      for(size_t c = 0; c < numberOfChannels; c++)
        dst[i] += bus->channel(static_cast<int>(c))->data()[i];
      dst[i] *= 1.f / float(numberOfChannels);
    }
  } else {
    fileData.samples.resize(numSamples * numberOfChannels);
    fileData.channelCount = static_cast<int>(numberOfChannels);
    float* dst = fileData.samples.data();
    for(size_t i = 0; i < numSamples; i++)
      for(size_t c = 0; c < numberOfChannels; c++)
        *dst++ = bus->channel(static_cast<int>(c))->data()[i];
  }
  fileData.sampleRate = static_cast<int>(bus->sampleRate());
  fileData.sourceFormat = nqr::PCM_FLT;

  nqr::EncoderParams params = { fileData.channelCount, nqr::PCM_FLT, nqr::DITHER_NONE };
  return nqr::EncoderError::NoError == nqr::encode_wav_to_disk(params, &fileData, path);
}

// Anchor a node JS object into a hidden "__nodes" array on its AudioContext
// AND give the node a JS-level "context" back-reference. lab's graph holds
// raw back-pointers to nodes, so letting QuickJS finalize a node wrapper
// while audio is still rendering corrupts the graph. The cycle node→context→
// __nodes→node is fine -QuickJS's cycle collector handles it, and as long
// as anything from the outside reaches one node, the whole graph stays live.
/* start/stop times are absolute context time in the engine. _self is protected, so the scheduler is reached through
   a pointer-to-member named via a derived class. */
struct SchedulerAccess : lab::AudioScheduledSourceNode {
  static double
  stop_seconds(lab::AudioScheduledSourceNode& n) {
    auto& sched = (n.*(&SchedulerAccess::_self))->_scheduler;
    return static_cast<double>(sched._stopWhen) / sched._sampleRate;
  }
};

static float
engine_when(lab::AudioScheduledSourceNode&, double when) {
  return static_cast<float>(std::max(0.0, when));
}

#ifndef QUICKJS_NG
/* reference count of an object, wherever this QuickJS keeps it
 *
 * ```c
 * js_refcount_of(JS_VALUE_GET_PTR(v), 0); // header at ptr - 4 (__js_rc) or at ptr (vanilla)
 * ```
 */
template<class P>
static auto
js_refcount_of(P ptr, int) -> decltype(__js_rc(ptr)->ref_count) {
  return __js_rc(ptr)->ref_count;
}

template<class P>
static int
js_refcount_of(P ptr, long) {
  return static_cast<JSRefCountHeader*>(ptr)->ref_count;
}
#endif

/* The anchor array is the only thing keeping a node alive once JS drops its references, so short-lived voices(a note's
   oscillators and gains) would pile up for the life of the context. A node can be released once JS can no longer reach
   it(the array holds its last reference) AND the graph no longer needs it:
   - a scheduled source that has stopped is silent, so it is cut from the graph;
   - any other node with no connected inputs or params only produces silence, so it is cut too, which lets a stopped
     voice's gain chain follow its oscillators in the next pass of the loop.
   Nodes are only ever cut from the graph while nothing in JS can reach them, and the graph edges hold raw node
   pointers, so the edges are removed under the render and graph locks before the wrappers are freed. */
static void
sweep_anchored_nodes(JSContext* ctx, JSValueConst ac_jsval, JSValueConst arr, uint32_t len) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::opaque<AudioContextPtr>(ac_jsval, js_audiocontext_class_id)))
    return;
  AudioContextPtr ac = *sac;

  std::vector<JSValue> vals(len);
  std::vector<char> dead(len, 0);

  qjsx::iterator it{ ctx, arr }, end{};
  std::copy(it, end, vals.begin());

  /*for(uint32_t i = 0; i < len; i++)
    vals[i] = JS_GetPropertyUint32(ctx, arr, i);*/

  /* The array's reference plus the one just taken above. */
  /* quickjs-ng keeps the reference count in its allocator header, not behind the object: not readable, so every node
   * counts as reachable and none is swept (nodes stay anchored until the context goes) */
  auto reachable_from_js = [](JSValueConst v) {
#ifdef QUICKJS_NG
    (void)v;
    return true;
#else
    return JS_IsObject(v) && js_refcount_of(JS_VALUE_GET_PTR(v), 0) > 2;
#endif
  };

  {
    lab::ContextRenderLock rLock(ac.get(), "AudioContext.sweepNodes");
    /* Apply queued connects first, or a node about to be connected would look orphaned. */
    ac->handlePreRenderTasks(rLock);
    lab::ContextGraphLock gLock(ac.get(), "AudioContext.sweepNodes");

    bool changed;
    do {
      changed = false;
      for(uint32_t i = 0; i < len; i++) {
        if(dead[i] || reachable_from_js(vals[i]))
          continue;
        JsAudioNode* w;
        if(!(w = any_audio_node(vals[i])) || !w->node)
          continue;
        const auto& nd = w->node;

        bool releasable = true;
        if(nd->isScheduledNode()) {
          auto st = nd->schedulingState();
          /* A stopped node is no longer pulled by the engine, so it can sit in STOPPING forever; past its stop time it is
           * silent. */
          bool past_stop = st == lab::SchedulingState::STOPPING &&
                           SchedulerAccess::stop_seconds(static_cast<lab::AudioScheduledSourceNode&>(*nd)) < ac->currentTime();
          /* a played out buffer source is UNSCHEDULED, but PLAYING in an engine without the patch; its cursor
           * is -1 in every quantum that renders nothing, and a started source renders in the quantum it starts */
          auto* sampled = dynamic_cast<lab::SampledAudioNode*>(nd.get());
          bool played_out = sampled && st == lab::SchedulingState::PLAYING && sampled->getCursor() < 0;
          releasable = st == lab::SchedulingState::UNSCHEDULED || st == lab::SchedulingState::FINISHED || past_stop || played_out;
        } else {
          for(int k = 0; k < nd->numberOfInputs() && releasable; k++) {
            std::shared_ptr<lab::AudioNodeInput> in;

            if((in = nd->input(k)) && in->numberOfConnections() > 0)
              releasable = false;
          }
          for(const auto& p : nd->params()) {
            if(p && p->numberOfConnections() > 0)
              releasable = false;
          }
        }
        if(!releasable)
          continue;

        for(int k = 0; k < nd->numberOfOutputs(); k++) {
          auto out = nd->output(k);
          if(out)
            lab::AudioNodeOutput::disconnectAll(gLock, out);
        }
        dead[i] = 1;
        changed = true;
      }
    } while(changed);
  }

  JSValue kept = JS_NewArray(ctx);
  uint32_t n = 0;
  for(uint32_t i = 0; i < len; i++)
    if(!dead[i])
      JS_SetPropertyUint32(ctx, kept, n++, JS_DupValue(ctx, vals[i]));
  JS_SetPropertyStr(ctx, ac_jsval, "__nodes", kept);
  /* Freeing the last references here runs the finalizers, outside the locks. */
  for(uint32_t i = 0; i < len; i++)
    JS_FreeValue(ctx, vals[i]);
}

/* m_channelCount without the engine's assert; see SchedulerAccess */
struct NodeAccess : lab::AudioNode {
  static int
  channel_count(lab::AudioNode& n) {
    return (n.*(&NodeAccess::_self))->m_channelCount;
  }
};

static void
anchor_node_in_context(JSContext* ctx, JSValueConst ac_jsval, JSValueConst node_jsval) {
  if(JS_IsUndefined(ac_jsval) || !JS_IsObject(ac_jsval))
    return;

  JS_SetPropertyStr(ctx, node_jsval, "context", JS_DupValue(ctx, ac_jsval));

  /* the engine starts a node at its output channel count (1), Web Audio
     at 2 */
  JsAudioNode* node;
  if((node = any_audio_node(node_jsval)) && NodeAccess::channel_count(*node->node) == 1 &&
     node->node->channelCountMode() == lab::ChannelCountMode::Max) {
    lab::ContextGraphLock gLock(node->ctx.get(), "AudioNode.channelCount");
    node->node->setChannelCount(gLock, 2);
  }

  JSValue arr;
  if(JS_IsUndefined(arr = JS_GetPropertyStr(ctx, ac_jsval, "__nodes")) || JS_IsException(arr)) {
    JS_FreeValue(ctx, arr);
    arr = JS_NewArray(ctx);
    JS_SetPropertyStr(ctx, ac_jsval, "__nodes", JS_DupValue(ctx, arr));
  }

  int64_t len = js_array_length(ctx, arr);

  /* Sweeping before the append keeps the node being created out of the sweep; the threshold doubles as a floor so a
     long-lived graph is not rescanned on every creation. */
  JSValue next_v = JS_GetPropertyStr(ctx, ac_jsval, "__nextSweep");
  uint32_t next = 64;
  if(JS_IsNumber(next_v))
    JS_ToUint32(ctx, &next, next_v);
  JS_FreeValue(ctx, next_v);
  if(len >= next) {
    sweep_anchored_nodes(ctx, ac_jsval, arr, len);
    JS_FreeValue(ctx, arr);
    arr = JS_GetPropertyStr(ctx, ac_jsval, "__nodes");
    len = js_array_length(ctx, arr);
    JS_SetPropertyStr(ctx, ac_jsval, "__nextSweep", JS_NewUint32(ctx, len + 64));
  }

  JS_SetPropertyUint32(ctx, arr, len, JS_DupValue(ctx, node_jsval));
  JS_FreeValue(ctx, arr);
}

static JSValue
make_audio_node_js(JSContext* ctx, JSValueConst proto, JSClassID class_id, std::shared_ptr<lab::AudioNode> node, AudioContextPtr ac) {
  return qjsx::wrap_proto<JsAudioNode>(ctx, proto, class_id, std::move(node), std::move(ac));
}

static JSValue
make_audio_param_js(JSContext* ctx, std::shared_ptr<lab::AudioParam> param) {
  return qjsx::wrap_proto<JsAudioParam>(ctx, audioparam_proto, js_audioparam_class_id, std::move(param));
}

static std::pair<lab::AudioStreamConfig, lab::AudioStreamConfig>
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

static JSValue
js_audiocontext_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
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
}

static JSValue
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
      return make_audio_node_js(ctx, audiodestinationnode_proto, js_audiodestinationnode_class_id, std::static_pointer_cast<lab::AudioNode>(dest), *sac);
    }
    case AC_PROP_LISTENER: {
      auto al = (*sac)->listener();
      JSValue ret = JS_NewObjectProtoClass(ctx, audiolistener_proto, js_audiolistener_class_id);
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
static int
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

/* Browser-style factories: browser code calls ctx.createGain() where the bindings only expose constructors. */
enum {
  CN_OSCILLATOR,
  CN_GAIN,
  CN_BIQUADFILTER,
  CN_DELAY,
  CN_CONVOLVER,
  CN_WAVESHAPER,
  CN_DYNAMICSCOMPRESSOR,
  CN_STEREOPANNER,
  CN_CHANNELMERGER,
  CN_CHANNELSPLITTER,
  CN_CONSTANTSOURCE,
  CN_ANALYSER,
  CN_BUFFERSOURCE,
};

static JSValue
js_audiocontext_create_node(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  if(!qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id))
    return JS_EXCEPTION;

  JSValueConst ctor;
  switch(magic) {
    case CN_OSCILLATOR: ctor = oscillatornode_ctor; break;
    case CN_GAIN: ctor = gainnode_ctor; break;
    case CN_BIQUADFILTER: ctor = biquadfilternode_ctor; break;
    case CN_DELAY: ctor = delaynode_ctor; break;
    case CN_CONVOLVER: ctor = convolvernode_ctor; break;
    case CN_WAVESHAPER: ctor = waveshapernode_ctor; break;
    case CN_DYNAMICSCOMPRESSOR: ctor = dynamicscompressornode_ctor; break;
    case CN_STEREOPANNER: ctor = stereopannernode_ctor; break;
    case CN_CHANNELMERGER: ctor = channelmergernode_ctor; break;
    case CN_CHANNELSPLITTER: ctor = channelsplitternode_ctor; break;
    case CN_CONSTANTSOURCE: ctor = constantsourcenode_ctor; break;
    case CN_ANALYSER: ctor = analysernode_ctor; break;
    case CN_BUFFERSOURCE: ctor = audiobuffersourcenode_ctor; break;
    default: return JS_ThrowInternalError(ctx, "unknown node factory");
  }

  JSValue opts = JS_UNDEFINED;
  if((magic == CN_DELAY || magic == CN_CHANNELMERGER || magic == CN_CHANNELSPLITTER) && argc > 0 && JS_IsNumber(argv[0])) {
    opts = JS_NewObject(ctx);
    const char* key = magic == CN_CHANNELMERGER    ? "numberOfInputs"
                      : magic == CN_CHANNELSPLITTER ? "numberOfOutputs"
                                                    : "maxDelayTime";
    JS_SetPropertyStr(ctx, opts, key, JS_DupValue(ctx, argv[0]));
  } else if(argc > 0 && JS_IsObject(argv[0])) {
    /* createWaveShaper({ curve }): the options object goes to the ctor */
    opts = JS_DupValue(ctx, argv[0]);
  }
  JSValueConst args[2] = { this_val, opts };
  JSValue ret = JS_CallConstructor(ctx, ctor, JS_IsObject(opts) ? 2 : 1, args);
  JS_FreeValue(ctx, opts);
  return ret;
}

static JSValue
js_audiocontext_create_iirfilter(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  if(!qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id))
    return JS_EXCEPTION;
  if(argc < 2)
    return JS_ThrowTypeError(ctx, "createIIRFilter requires(feedforward, feedback)");

  JSValue opts = JS_NewObject(ctx);
  JS_SetPropertyStr(ctx, opts, "feedforward", JS_DupValue(ctx, argv[0]));
  JS_SetPropertyStr(ctx, opts, "feedback", JS_DupValue(ctx, argv[1]));
  JSValueConst args[2] = { this_val, opts };
  JSValue ret = JS_CallConstructor(ctx, iirfilternode_ctor, 2, args);
  JS_FreeValue(ctx, opts);
  return ret;
}

static JSValue
js_audiocontext_create_buffer(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  if(!qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id))
    return JS_EXCEPTION;
  if(argc < 3)
    return JS_ThrowTypeError(ctx, "createBuffer requires(numberOfChannels, length, sampleRate)");

  const char* keys[3] = { "numberOfChannels", "length", "sampleRate" };
  JSValue opts = JS_NewObject(ctx);
  for(int i = 0; i < 3; i++)
    JS_SetPropertyStr(ctx, opts, keys[i], JS_DupValue(ctx, argv[i]));
  JSValue ret = JS_CallConstructor(ctx, audiobuffer_ctor, 1, &opts);
  JS_FreeValue(ctx, opts);
  return ret;
}

static JSValue
resolved_promise(JSContext* ctx) {
  JSValue resolving[2], undef = JS_UNDEFINED;
  JSValue promise = JS_NewPromiseCapability(ctx, resolving);
  JS_FreeValue(ctx, JS_Call(ctx, resolving[0], JS_UNDEFINED, 1, &undef));
  JS_FreeValue(ctx, resolving[0]);
  JS_FreeValue(ctx, resolving[1]);
  return promise;
}

/* ids of ended nodes, from the engine thread to the JS thread */
struct EndedQueue {
  std::mutex lock;
  std::vector<uint32_t> ids; // 0: no more events can come
  int fd[2] = { -1, -1 };    // the reader is woken by one byte per id
  uint32_t pending = 0;      // JS thread only

  ~EndedQueue() {
    if(fd[0] >= 0)
      close(fd[0]), close(fd[1]);
  }

  void
  push(uint32_t id) {
    {
      std::lock_guard<std::mutex> g(lock);
      ids.push_back(id);
    }
    char c = 0;
    if(write(fd[1], &c, 1) < 0) {
    } // a full pipe already has a wake-up in it
  }
};

static thread_local std::map<lab::AudioContext*, std::shared_ptr<EndedQueue>> ended_queues;
static thread_local uint32_t ended_last_id;

/* runs the engine's queued events; `done` when no further one can come */
static void
ended_dispatch(lab::AudioContext& ac, bool done) {
  ac.dispatchEvents();
  auto it = ended_queues.find(&ac);
  if(done && it != ended_queues.end())
    it->second->push(0);
}

/* OfflineAudioContext rendering: startRendering() renders quantum by quantum until a scheduled suspend(t) frame
 * is reached, resolves that suspend promise and stops; resume() carries on, the last quantum resolves the
 * startRendering() promise.
 *
 * ```js
 * ctx.suspend(0.5).then(() => { read(analyser); ctx.resume(); });
 * const buf = await ctx.startRendering();
 * ```
 *
 * state is kept per lab::AudioContext, in offline_state, until rendering has finished.
 */
struct OfflineRender {
  std::shared_ptr<lab::AudioBus> result, scratch;
  int length = 0, rendered = 0, channels = 0;
  bool started = false, suspended = false;
  JSValue done[2] = { JS_UNDEFINED, JS_UNDEFINED }; // startRendering promise: resolve, reject
  std::map<int, std::array<JSValue, 2>> suspends;   // quantum frame -> suspend promise: resolve, reject
};

static std::map<lab::AudioContext*, OfflineRender> offline_state;

static void
offline_free(JSRuntime* rt, OfflineRender& st) {
  for(JSValue& v : st.done)
    JS_FreeValueRT(rt, v);
  for(auto& [frame, funcs] : st.suspends)
    for(JSValue& v : funcs)
      JS_FreeValueRT(rt, v);
}

static JSValue
rejected_promise(JSContext* ctx, const char* name, const char* message) {
  JSValue resolving[2];
  JSValue promise = JS_NewPromiseCapability(ctx, resolving);
  JSValue err = JS_NewError(ctx);
  JS_SetPropertyStr(ctx, err, "name", JS_NewString(ctx, name));
  JS_SetPropertyStr(ctx, err, "message", JS_NewString(ctx, message));
  JS_FreeValue(ctx, JS_Call(ctx, resolving[1], JS_UNDEFINED, 1, &err));
  JS_FreeValue(ctx, err);
  JS_FreeValue(ctx, resolving[0]);
  JS_FreeValue(ctx, resolving[1]);
  return promise;
}

/* renders until the next suspend frame or the end; settles the promise of whichever it reached.
 * returns true once the render has finished, so the caller can mark the context as done. */
static bool
offline_run(JSContext* ctx, AudioContextPtr ac, OfflineRender& st) {
  const int quantum = lab::AudioNode::ProcessingSizeInFrames;
  auto dest = ac->destinationNode();

  while(st.rendered < st.length) {
    auto it = st.suspends.find(st.rendered);

    if(it != st.suspends.end()) {
      JSValue undef = JS_UNDEFINED;
      JS_FreeValue(ctx, JS_Call(ctx, it->second[0], JS_UNDEFINED, 1, &undef));
      JS_FreeValue(ctx, it->second[0]);
      JS_FreeValue(ctx, it->second[1]);
      st.suspends.erase(it);
      ended_dispatch(*ac, false);
      st.suspended = true;
      return false;
    }

    dest->offlineRender(st.scratch.get(), quantum);
    int n = std::min(quantum, st.length - st.rendered);
    for(int c = 0; c < st.channels; c++)
      memcpy(st.result->channel(c)->mutableData() + st.rendered, st.scratch->channel(c)->data(), n * sizeof(float));
    st.rendered += n;
  }

  ended_dispatch(*ac, true);
  JSValue ab = make_audio_buffer_js(ctx, st.result);
  JS_FreeValue(ctx, JS_Call(ctx, st.done[0], JS_UNDEFINED, 1, &ab));
  JS_FreeValue(ctx, ab);
  offline_free(JS_GetRuntime(ctx), st);
  offline_state.erase(ac.get());
  return true;
}

/* a context that has rendered rejects suspend() and a second startRendering(); the flag lives on the JS object. */
static void
offline_mark_done(JSContext* ctx, JSValueConst this_val) {
  JS_DefinePropertyValueStr(ctx, this_val, "__offlineDone", JS_TRUE, 0);
}

static bool
offline_is_done(JSContext* ctx, JSValueConst this_val) {
  return qjsx::property_default(ctx, this_val, "__offlineDone", false);
}

enum { CL_RESUME, CL_SUSPEND, CL_CLOSE };

/* suspend(t): pauses an offline render at the first quantum boundary at or after t seconds.
 * rejects with InvalidStateError for a time that is rendered already, taken or beyond the length. */
static JSValue
js_offline_suspend(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], AudioContextPtr ac) {
  double t = 0;
  if(argc < 1 || qjsx::value(ctx, argv[0], t))
    return argc < 1 ? JS_ThrowTypeError(ctx, "suspend requires a time in seconds") : JS_EXCEPTION;
  if(!(t >= 0))
    return JS_ThrowRangeError(ctx, "suspend time must not be negative");
  if(offline_is_done(ctx, this_val))
    return rejected_promise(ctx, "InvalidStateError", "cannot suspend an offline context that has finished rendering");

  const int quantum = lab::AudioNode::ProcessingSizeInFrames;
  int32_t length = qjsx::property_default(ctx, this_val, "__offlineLength", 0);
  OfflineRender& st = offline_state[ac.get()];
  int frame; // 1e-6: 8 * 128 / 44100 s stays 8 quanta

  if((frame = static_cast<int>(std::ceil(t * ac->sampleRate() / quantum - 1e-6)) * quantum) < st.rendered ||
     (st.started && frame == st.rendered) || frame >= length || st.suspends.count(frame))
    return rejected_promise(ctx, "InvalidStateError", "cannot schedule a suspend at that time");

  JSValue promise = JS_NewPromiseCapability(ctx, st.suspends[frame].data());
  return promise;
}

/* resume(): continues an offline render that is paused at a suspend time. */
static JSValue
js_offline_resume(JSContext* ctx, JSValueConst this_val, AudioContextPtr ac) {
  auto it = offline_state.find(ac.get());

  if(it != offline_state.end() && it->second.suspended) {
    it->second.suspended = false;
    if(offline_run(ctx, ac, it->second))
      offline_mark_done(ctx, this_val);
  }
  return resolved_promise(ctx);
}

/* An offline context is driven by startRendering(), suspend(t) and resume(); close() is a no-op there. */
static JSValue
js_audiocontext_lifecycle(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id)))
    return JS_EXCEPTION;
  if((*sac)->isOfflineContext()) {
    switch(magic) {
      case CL_SUSPEND: return js_offline_suspend(ctx, this_val, argc, argv, *sac);
      case CL_RESUME: return js_offline_resume(ctx, this_val, *sac);
    }
  } else {
    switch(magic) {
      /* lazyInitialize also spawns the graph update thread; resume() alone would only restart the device stream. */
      case CL_RESUME:
        (*sac)->lazyInitialize();
        (*sac)->resume();
        break;
      case CL_SUSPEND: (*sac)->suspend(); break;
      case CL_CLOSE:
        (*sac)->close();
        ended_dispatch(**sac, true);
        break;
    }
  }
  return resolved_promise(ctx);
}

static JSValue
js_audiocontext_start_rendering(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac;
  if(!(ac = *sac)->isOfflineContext())
    return JS_ThrowTypeError(ctx, "startRendering is only valid on an offline AudioContext");

  auto dest = ac->destinationNode();
  if(!dest || !dest->device())
    return JS_ThrowInternalError(ctx, "offline AudioContext has no destination");

  int32_t length;
  if((length = qjsx::property_default(ctx, this_val, "__offlineLength", 0)) <= 0)
    return JS_ThrowTypeError(ctx, "offline AudioContext has no render length");

  if(offline_is_done(ctx, this_val))
    return rejected_promise(ctx, "InvalidStateError", "startRendering was already called");

  OfflineRender& st = offline_state[ac.get()];
  if(st.started)
    return rejected_promise(ctx, "InvalidStateError", "startRendering was already called");

  st.channels = static_cast<int>(dest->device()->getOutputConfig().desired_channels);
  st.result = std::make_shared<lab::AudioBus>(st.channels, length, true);
  st.result->setSampleRate(ac->sampleRate());
  st.scratch = std::make_shared<lab::AudioBus>(st.channels, lab::AudioNode::ProcessingSizeInFrames, true);
  st.length = length;
  st.started = true;

  JSValue promise = JS_NewPromiseCapability(ctx, st.done);
  if(offline_run(ctx, ac, st))
    offline_mark_done(ctx, this_val);
  return promise;
}

static JSClassDef js_audiocontext_class = {
  .class_name = "AudioContext",
  .finalizer = qjsx::finalize<AudioContextPtr, js_audiocontext_class_id>,
};

// Shared BaseAudioContext-equivalent members, applied to both
// audiocontext_proto and offlineaudiocontext_proto.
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

// AudioContext-only.
static const JSCFunctionListEntry js_audiocontext_funcs[] = {
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioContext", JS_PROP_CONFIGURABLE),
};

// OfflineAudioContext-only: startRendering()/length have no meaning(and no
// spec presence) on a realtime AudioContext.
static const JSCFunctionListEntry js_offlineaudiocontext_funcs[] = {
  JS_CGETSET_MAGIC_DEF("length", js_audiocontext_get, 0, AC_PROP_LENGTH),
  JS_CFUNC_DEF("startRendering", 0, js_audiocontext_start_rendering),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "OfflineAudioContext", JS_PROP_CONFIGURABLE),
};

/* ---------- shared AudioNode methods ---------- */

static JSValue
js_audionode_connect(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioNode* src;
  if(!(src = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "connect requires a destination");

  JsAudioNode* dst;
  if((dst = any_audio_node(argv[0]))) {
    int32_t srcIdx, dstIdx;
    if(get_index(ctx, argc, argv, 1, src->node->numberOfOutputs(), "output", srcIdx) ||
       get_index(ctx, argc, argv, 2, dst->node->numberOfInputs(), "input", dstIdx))
      return JS_EXCEPTION;
    src->ctx->connect(dst->node, src->node, dstIdx, srcIdx);
    return JS_DupValue(ctx, argv[0]);
  }

  JsAudioParam* dstParam;
  if((dstParam = any_audio_param(argv[0]))) {
    int32_t srcIdx;
    if(get_index(ctx, argc, argv, 1, src->node->numberOfOutputs(), "output", srcIdx))
      return JS_EXCEPTION;
    src->ctx->connectParam(dstParam->param, src->node, srcIdx);
    return JS_UNDEFINED;
  }

  return JS_ThrowTypeError(ctx, "destination must be an AudioNode or AudioParam");
}

/* The engine's queued disconnect is deferred and ramps the node out, so a connect() issued right after it is applied
   first and then wiped by the pending disconnect(and the ramp leaves a pass-through node stopped). WebAudio code
   calls disconnect() and connect() back to back, so flush the queued connections and cut the edges here, in program
   order. A null `dst` cuts every edge; an index of -1 means every output or input. */
static void
disconnect_now(
    const AudioContextPtr& ac, const std::shared_ptr<lab::AudioNode>& src, const std::shared_ptr<lab::AudioNode>& dst,
    int srcIdx, int dstIdx
) {
  lab::ContextRenderLock rLock(ac.get(), "AudioNode.disconnect");
  ac->handlePreRenderTasks(rLock);
  lab::ContextGraphLock gLock(ac.get(), "AudioNode.disconnect");

  for(int o = 0; o < src->numberOfOutputs(); o++) {
    auto out = src->output(o);
    if(!out || (srcIdx >= 0 && o != srcIdx))
      continue;
    if(!dst) {
      lab::AudioNodeOutput::disconnectAll(gLock, out);
      continue;
    }
    for(int i = 0; i < dst->numberOfInputs(); i++) {
      auto in = dst->input(i);
      if(in && (dstIdx < 0 || i == dstIdx))
        lab::AudioNodeInput::disconnect(gLock, in, out);
    }
  }
}

static JSValue
js_audionode_disconnect(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioNode* src;
  if(!(src = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");

  int outputs = src->node->numberOfOutputs();
  int32_t output = -1, input = -1;

  if(argc < 1 || JS_IsUndefined(argv[0])) {
    disconnect_now(src->ctx, src->node, nullptr, -1, -1);
    return JS_UNDEFINED;
  }

  if(JS_IsNumber(argv[0])) {
    if(get_index(ctx, argc, argv, 0, outputs, "output", output))
      return JS_EXCEPTION;
    disconnect_now(src->ctx, src->node, nullptr, output, -1);
    return JS_UNDEFINED;
  }

  bool has_output;
  if((has_output = argc > 1 && !JS_IsUndefined(argv[1])) && get_index(ctx, argc, argv, 1, outputs, "output", output))
    return JS_EXCEPTION;

  JsAudioNode* dst;
  if((dst = any_audio_node(argv[0]))) {
    if(argc > 2 && !JS_IsUndefined(argv[2]) &&
       get_index(ctx, argc, argv, 2, dst->node->numberOfInputs(), "input", input))
      return JS_EXCEPTION;
    disconnect_now(src->ctx, src->node, dst->node, output, input);
    return JS_UNDEFINED;
  }

  JsAudioParam* dstParam;
  if((dstParam = any_audio_param(argv[0]))) {
    for(int o = 0; o < outputs; o++)
      if(!has_output || o == output)
        src->ctx->disconnectParam(dstParam->param, src->node, o);
    return JS_UNDEFINED;
  }

  return JS_ThrowTypeError(ctx, "destination must be an AudioNode or AudioParam");
}

static JSValue
js_audionode_io_count(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  return JS_NewInt32(ctx, magic == 0 ? w->node->numberOfInputs() : w->node->numberOfOutputs());
}

static const char* const channel_count_modes[] = { "max", "clamped-max", "explicit" };
static const char* const channel_interpretations[] = { "speakers", "discrete" };

enum { CHANNEL_COUNT, CHANNEL_COUNT_MODE, CHANNEL_INTERPRETATION };

static JSValue
js_audionode_get_channel(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");

  switch(magic) {
    case CHANNEL_COUNT: {
      int n = NodeAccess::channel_count(*w->node);
      return JS_NewInt32(ctx, n ? n : 2);
    }
    case CHANNEL_COUNT_MODE: return JS_NewString(ctx, channel_count_modes[static_cast<int>(w->node->channelCountMode())]);
  }
  return JS_NewString(ctx, channel_interpretations[static_cast<int>(w->node->channelInterpretation())]);
}

static JSValue
js_audionode_set_channel(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");

  if(magic == CHANNEL_COUNT) {
    double d;
    if(JS_ToFloat64(ctx, &d, value))
      return JS_EXCEPTION;
    if(!(d >= 1 && d <= 32 && d == static_cast<int>(d)))
      return JS_ThrowRangeError(ctx, "channelCount must be an integer in [1, 32]");
    lab::ContextGraphLock gLock(w->ctx.get(), "AudioNode.channelCount");
    w->node->setChannelCount(gLock, static_cast<int>(d));
    return JS_UNDEFINED;
  }

  const char* s;
  if(!(s = JS_ToCString(ctx, value)))
    return JS_EXCEPTION;

  if(magic == CHANNEL_COUNT_MODE) {
    for(int i = 0; i < 3; i++)
      if(!strcmp(s, channel_count_modes[i])) {
        lab::ContextGraphLock gLock(w->ctx.get(), "AudioNode.channelCountMode");
        if(i != 0 && NodeAccess::channel_count(*w->node) == 0)
          w->node->setChannelCount(gLock, 2);
        w->node->setChannelCountMode(gLock, static_cast<lab::ChannelCountMode>(i));
      }
  } else {
    for(int i = 0; i < 2; i++)
      if(!strcmp(s, channel_interpretations[i]))
        w->node->setChannelInterpretation(static_cast<lab::ChannelInterpretation>(i));
  }

  JS_FreeCString(ctx, s);
  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_audionode_funcs[] = {
  JS_CFUNC_DEF("connect", 1, js_audionode_connect),
  JS_CFUNC_DEF("disconnect", 0, js_audionode_disconnect),
  JS_CGETSET_MAGIC_DEF("numberOfInputs", js_audionode_io_count, 0, 0),
  JS_CGETSET_MAGIC_DEF("numberOfOutputs", js_audionode_io_count, 0, 1),
  JS_CGETSET_MAGIC_DEF("channelCount", js_audionode_get_channel, js_audionode_set_channel, CHANNEL_COUNT),
  JS_CGETSET_MAGIC_DEF("channelCountMode", js_audionode_get_channel, js_audionode_set_channel, CHANNEL_COUNT_MODE),
  JS_CGETSET_MAGIC_DEF("channelInterpretation", js_audionode_get_channel, js_audionode_set_channel, CHANNEL_INTERPRETATION),
};

/* os.setReadHandler(fd, fn), imported once per context; fn null removes */
static int
ended_set_read_handler(JSContext* ctx, JSValueConst ac_obj, int fd, JSValueConst fn) {
  JSValue set;

  if(JS_IsUndefined(set = JS_GetPropertyStr(ctx, ac_obj, "__setReadHandler"))) {
    static const char src[] = "export { setReadHandler } from 'os';";
    JSValue mod;
    if(JS_IsException(mod = JS_Eval(ctx, src, sizeof(src) - 1, "<onended>", JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY)))
      return -1;
    JSModuleDef* def = static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(mod));
    JSValue r; // consumes mod
    if(JS_IsException(r = JS_EvalFunction(ctx, mod)))
      return -1;
    JS_FreeValue(ctx, r);
    JSValue ns = JS_GetModuleNamespace(ctx, def);
    set = JS_GetPropertyStr(ctx, ns, "setReadHandler");
    JS_FreeValue(ctx, ns);
    JS_DefinePropertyValueStr(ctx, ac_obj, "__setReadHandler", JS_DupValue(ctx, set), 0);
  }

  JSValueConst args[2] = { JS_NewInt32(ctx, fd), fn };
  JSValue r = JS_Call(ctx, set, JS_UNDEFINED, 2, args);
  JS_FreeValue(ctx, set);
  if(JS_IsException(r))
    return -1;
  JS_FreeValue(ctx, r);
  return 0;
}

/* forgets a pending node; 1 when it was pending */
static int
ended_drop(JSContext* ctx, JSValueConst map, uint32_t id) {
  JSAtom key = JS_NewAtomUInt32(ctx, id);
  int had;
  if((had = JS_HasProperty(ctx, map, key)) > 0)
    JS_DeleteProperty(ctx, map, key, 0);
  JS_FreeAtom(ctx, key);
  return had > 0;
}

/* unregisters once nothing is pending */
static int
ended_idle(JSContext* ctx, JSValueConst ac_obj, lab::AudioContext* ac) {
  auto it = ended_queues.find(ac);
  if(it == ended_queues.end() || it->second->pending)
    return 0;
  int r = ended_set_read_handler(ctx, ac_obj, it->second->fd[0], JS_NULL);
  ended_queues.erase(ac);
  return r;
}

/* the read handler: calls onended of every node whose id has arrived */
static JSValue
ended_drain(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic, JSValue* data) {
  AudioContextPtr* sac = qjsx::opaque<AudioContextPtr>(data[0], js_audiocontext_class_id);
  auto it = ended_queues.find(sac->get());
  if(it == ended_queues.end())
    return JS_UNDEFINED;

  std::shared_ptr<EndedQueue> q = it->second;
  char buf[64];
  if(read(q->fd[0], buf, sizeof(buf)) < 0)
    return JS_UNDEFINED;

  std::vector<uint32_t> ids;
  {
    std::lock_guard<std::mutex> g(q->lock);
    ids.swap(q->ids);
  }

  JSValue map = JS_GetPropertyStr(ctx, data[0], "__ended"), error = JS_UNINITIALIZED;

  for(uint32_t id : ids) {
    if(id == 0) {
      q->pending = 0;
      JS_SetPropertyStr(ctx, data[0], "__ended", JS_NewObject(ctx));
      break;
    }

    JSValue node;
    if(JS_IsUndefined(node = JS_GetPropertyUint32(ctx, map, id)) || !ended_drop(ctx, map, id)) {
      JS_FreeValue(ctx, node);
      continue;
    }
    q->pending--;

    JSValue fn;
    if(JS_IsFunction(ctx, (fn = JS_GetPropertyStr(ctx, node, "__onended")))) {
      JSValue ev = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, ev, "type", JS_NewString(ctx, "ended"));
      JS_SetPropertyStr(ctx, ev, "target", JS_DupValue(ctx, node));
      JSValue r;
      if(JS_IsException(r = JS_Call(ctx, fn, node, 1, &ev))) { // keep delivering, rethrow the last one
        JS_FreeValue(ctx, error);
        error = JS_GetException(ctx);
      }
      JS_FreeValue(ctx, r);
      JS_FreeValue(ctx, ev);
    }
    JS_FreeValue(ctx, fn);
    JS_FreeValue(ctx, node);
  }

  JS_FreeValue(ctx, map);
  if(ended_idle(ctx, data[0], sac->get()))
    return JS_EXCEPTION;
  if(!JS_IsUninitialized(error))
    return JS_Throw(ctx, error);
  return JS_UNDEFINED;
}

/* makes the node pending or not, after onended or start() changed it.
 * `starting`: the engine's start() has not run yet */
static int
ended_arm(JSContext* ctx, JSValueConst node_obj, bool starting) {
  JsAudioNode* w = any_audio_node(node_obj);
  auto s = std::dynamic_pointer_cast<lab::AudioScheduledSourceNode>(w->node);
  if(!s)
    return 0;

  lab::SchedulingState state = s->playbackState();
  bool ended = !starting && (state == lab::SchedulingState::UNSCHEDULED || state == lab::SchedulingState::FINISHED);

  JSValue ac_obj = JS_GetPropertyStr(ctx, node_obj, "context");
  JSValue fn = JS_GetPropertyStr(ctx, node_obj, "__onended");
  JSValue map = JS_GetPropertyStr(ctx, ac_obj, "__ended");
  uint32_t id = qjsx::property_default(ctx, node_obj, "__ended_id", 0u);
  bool want = JS_IsFunction(ctx, fn) && qjsx::property_default(ctx, node_obj, "__started", false) && !ended &&
              !offline_is_done(ctx, ac_obj);
  int ret = 0;

  if(!JS_IsObject(map)) {
    JS_FreeValue(ctx, map);
    map = JS_NewObject(ctx);
    JS_DefinePropertyValueStr(ctx, ac_obj, "__ended", JS_DupValue(ctx, map), JS_PROP_WRITABLE);
  }

  auto it = ended_queues.find(w->ctx.get());
  auto q = it != ended_queues.end() ? it->second : nullptr;

  if(want) {
    if(!q) {
      q = std::make_shared<EndedQueue>();
      if(pipe(q->fd)) {
        JS_ThrowInternalError(ctx, "onended: cannot create a pipe");
        ret = -1;
      } else {
        fcntl(q->fd[1], F_SETFL, O_NONBLOCK);
        JSValue drain = JS_NewCFunctionData(ctx, ended_drain, 0, 0, 1, &ac_obj);
        ret = ended_set_read_handler(ctx, ac_obj, q->fd[0], drain);
        JS_FreeValue(ctx, drain);
        if(!ret)
          ended_queues[w->ctx.get()] = q;
      }
    }
    if(!ret) {
      if(!id) {
        id = ++ended_last_id;
        JS_DefinePropertyValueStr(ctx, node_obj, "__ended_id", JS_NewUint32(ctx, id), JS_PROP_WRITABLE);
      }
      JSValue held;
      if(JS_IsUndefined(held = JS_GetPropertyUint32(ctx, map, id))) {
        q->pending++;
        JS_SetPropertyUint32(ctx, map, id, JS_DupValue(ctx, node_obj));
      }
      JS_FreeValue(ctx, held);
      lab::ContextRenderLock rLock(w->ctx.get(), "onended");
      s->setOnEnded([q, id] { q->push(id); });
    }
  } else if(q && id && ended_drop(ctx, map, id)) {
    q->pending--;
    ret = ended_idle(ctx, ac_obj, w->ctx.get());
  }

  JS_FreeValue(ctx, map);
  JS_FreeValue(ctx, fn);
  JS_FreeValue(ctx, ac_obj);
  return ret;
}

/* to be called by every start(), before the engine's */
static int
ended_started(JSContext* ctx, JSValueConst node_obj) {
  JS_DefinePropertyValueStr(ctx, node_obj, "__started", JS_TRUE, 0);
  return ended_arm(ctx, node_obj, true);
}

static JSValue
js_scheduledsource_get_onended(JSContext* ctx, JSValueConst this_val) {
  if(!any_audio_node(this_val))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  JSValue fn = JS_GetPropertyStr(ctx, this_val, "__onended");
  return JS_IsUndefined(fn) ? JS_NULL : fn;
}

static JSValue
js_scheduledsource_set_onended(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  if(!any_audio_node(this_val))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  JS_DefinePropertyValueStr(ctx, this_val, "__onended",
                            JS_IsFunction(ctx, value) ? JS_DupValue(ctx, value) : JS_NULL,
                            JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
  return ended_arm(ctx, this_val, false) ? JS_EXCEPTION : JS_UNDEFINED;
}

/* indexed by lab::SchedulingState */
static const char* const playback_states[] = { "unscheduled", "scheduled",  "fade_in",   "playing",
                                               "stopping",    "resetting", "finishing", "finished" };

enum { SS_PLAYBACK_STATE, SS_HAS_FINISHED, SS_PLAYING_OR_SCHEDULED, SS_START_WHEN };

static JSValue
js_scheduledsource_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioNode* w = any_audio_node(this_val);
  auto s = w ? std::dynamic_pointer_cast<lab::AudioScheduledSourceNode>(w->node) : nullptr;
  if(!s)
    return JS_ThrowTypeError(ctx, "this is not an AudioScheduledSourceNode");

  switch(magic) {
    case SS_PLAYBACK_STATE: return JS_NewString(ctx, playback_states[static_cast<int>(s->playbackState())]);
    case SS_HAS_FINISHED: return JS_NewBool(ctx, s->hasFinished());
    case SS_PLAYING_OR_SCHEDULED: return JS_NewBool(ctx, s->isPlayingOrScheduled());
  }
  return JS_NewInt64(ctx, static_cast<int64_t>(s->startWhen())); // -1: not scheduled
}

/* ---------- shared AudioScheduledSourceNode methods ---------- */
// start(when)/stop(when) are defined on lab::AudioScheduledSourceNode itself,
// so Oscillator/Noise/AudioBufferSource can all share one implementation.
// AudioBufferSourceNode overrides start() on its own proto for its extra
// offset/loop arguments but still inherits this stop().

static JSValue
js_scheduledsource_start(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  auto s = std::dynamic_pointer_cast<lab::AudioScheduledSourceNode>(w->node);
  if(!s)
    return JS_ThrowInternalError(ctx, "not a scheduled source node");
  float when = 0.0f;
  if(argc > 0) {
    double t;
    if(qjsx::value(ctx, argv[0], t))
      return JS_EXCEPTION;
    when = engine_when(*s, t);
  }
  if(ended_started(ctx, this_val))
    return JS_EXCEPTION;
  s->start(when);
  return JS_UNDEFINED;
}

static JSValue
js_scheduledsource_stop(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  auto s = std::dynamic_pointer_cast<lab::AudioScheduledSourceNode>(w->node);
  if(!s)
    return JS_ThrowInternalError(ctx, "not a scheduled source node");
  float when = 0.0f;
  if(argc > 0) {
    double t;
    if(qjsx::value(ctx, argv[0], t))
      return JS_EXCEPTION;
    when = engine_when(*s, t);
  }
  s->stop(when);
  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_audioscheduledsourcenode_funcs[] = {
  JS_CFUNC_DEF("start", 0, js_scheduledsource_start),
  JS_CFUNC_DEF("stop", 0, js_scheduledsource_stop),
  JS_CGETSET_DEF("onended", js_scheduledsource_get_onended, js_scheduledsource_set_onended),
  JS_CGETSET_MAGIC_DEF("playbackState", js_scheduledsource_get, 0, SS_PLAYBACK_STATE),
  JS_CGETSET_MAGIC_DEF("hasFinished", js_scheduledsource_get, 0, SS_HAS_FINISHED),
  JS_CGETSET_MAGIC_DEF("isPlayingOrScheduled", js_scheduledsource_get, 0, SS_PLAYING_OR_SCHEDULED),
  JS_CGETSET_MAGIC_DEF("startWhen", js_scheduledsource_get, 0, SS_START_WHEN),
};

/* ---------- AudioDestinationNode ---------- */

static JSValue
js_audiodestinationnode_get_name(JSContext* ctx, JSValueConst this_val) {
  JsAudioNode* w;
  if(!(w = qjsx::self<JsAudioNode>(ctx, this_val, js_audiodestinationnode_class_id)))
    return JS_EXCEPTION;
  return JS_NewString(ctx, w->node->name());
}

static JSValue
js_audiodestinationnode_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return JS_ThrowTypeError(ctx, "use AudioContext.destination instead");
}

static JSClassDef js_audiodestinationnode_class = {
  .class_name = "AudioDestinationNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_audiodestinationnode_class_id>,
};

static const JSCFunctionListEntry js_audiodestinationnode_funcs[] = {
  JS_CGETSET_DEF("name", js_audiodestinationnode_get_name, NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioDestinationNode", JS_PROP_CONFIGURABLE),
};

/* ---------- OscillatorNode ---------- */

static lab::OscillatorType
parse_oscillator_type(const char* s) {
  if(!s)
    return lab::OscillatorType::SINE;
  if(!strcmp(s, "sine"))
    return lab::OscillatorType::SINE;
  if(!strcmp(s, "square"))
    return lab::OscillatorType::SQUARE;
  if(!strcmp(s, "sawtooth"))
    return lab::OscillatorType::SAWTOOTH;
  if(!strcmp(s, "triangle"))
    return lab::OscillatorType::TRIANGLE;
  if(!strcmp(s, "fast-sine"))
    return lab::OscillatorType::FAST_SINE;
  if(!strcmp(s, "falling-sawtooth"))
    return lab::OscillatorType::FALLING_SAWTOOTH;
  return lab::OscillatorType::SINE;
}

static const char*
osc_type_to_string(lab::OscillatorType t) {
  switch(t) {
    case lab::OscillatorType::SINE: return "sine";
    case lab::OscillatorType::FAST_SINE: return "fast-sine";
    case lab::OscillatorType::SQUARE: return "square";
    case lab::OscillatorType::SAWTOOTH: return "sawtooth";
    case lab::OscillatorType::FALLING_SAWTOOTH: return "falling-sawtooth";
    case lab::OscillatorType::TRIANGLE: return "triangle";
    case lab::OscillatorType::CUSTOM: return "custom";
    default: return "sine";
  }
}

static JSValue
js_oscillator_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "OscillatorNode requires an AudioContext");

  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;

  auto osc = std::make_shared<lab::OscillatorNode>(*ac);

  if(argc > 1 && JS_IsObject(argv[1])) {
    int r;
    const char* s = nullptr;
    double f = 0, d = 0;

    if((r = qjsx::option(ctx, argv[1], "type", s)) < 0)
      return JS_EXCEPTION;
    if(r > 0) {
      osc->setType(parse_oscillator_type(s));
      qjsx::release(ctx, s);
    }

    if((r = qjsx::option(ctx, argv[1], "frequency", f)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      osc->frequency()->setValue((float)f);

    if((r = qjsx::option(ctx, argv[1], "detune", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      osc->detune()->setValue((float)d);
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_oscillatornode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(osc), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

enum {
  OSC_PROP_TYPE,
  OSC_PROP_FREQUENCY,
  OSC_PROP_DETUNE,
};

static JSValue
js_oscillator_get(JSContext* ctx, JSValueConst this_val, int magic) {
  std::shared_ptr<lab::OscillatorNode> osc;

  if(node_as(ctx, this_val, osc))
    return JS_EXCEPTION;

  switch(magic) {
    case OSC_PROP_TYPE: return JS_NewString(ctx, osc_type_to_string(osc->type()));
    case OSC_PROP_FREQUENCY: return make_audio_param_js(ctx, osc->frequency());
    case OSC_PROP_DETUNE: return make_audio_param_js(ctx, osc->detune());
  }
  return JS_UNDEFINED;
}

static JSValue
js_oscillator_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  std::shared_ptr<lab::OscillatorNode> osc;

  if(node_as(ctx, this_val, osc))
    return JS_EXCEPTION;

  if(magic == OSC_PROP_TYPE) {
    const char* s;
    if((s = JS_ToCString(ctx, value))) {
      osc->setType(parse_oscillator_type(s));
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSClassDef js_oscillatornode_class = {
  .class_name = "OscillatorNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_oscillatornode_class_id>,
};

static const JSCFunctionListEntry js_oscillatornode_funcs[] = {
  JS_CGETSET_MAGIC_DEF("type", js_oscillator_get, js_oscillator_set, OSC_PROP_TYPE),
  JS_CGETSET_MAGIC_DEF("frequency", js_oscillator_get, 0, OSC_PROP_FREQUENCY),
  JS_CGETSET_MAGIC_DEF("detune", js_oscillator_get, 0, OSC_PROP_DETUNE),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "OscillatorNode", JS_PROP_CONFIGURABLE),
};

/* ---------- GainNode ---------- */

static JSValue
js_gain_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "GainNode requires an AudioContext");
  AudioContextPtr ac;

  if(qjsx::get_opaque(ctx, argv[0], js_audiocontext_class_id, ac))
    return JS_EXCEPTION;

  auto g = std::make_shared<lab::GainNode>(*ac);

  float gain;

  if(argc > 1 && JS_IsObject(argv[1])) {
    int r;
    if((r = qjsx::option(ctx, argv[1], "gain", gain)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      g->gain()->setValue(gain);
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap(ctx, new_target, js_gainnode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(g), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_gain_get_gain(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::GainNode> g;

  if(node_as(ctx, this_val, g))
    return JS_EXCEPTION;

  return make_audio_param_js(ctx, g->gain());
}

static JSClassDef js_gainnode_class = {
  .class_name = "GainNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_gainnode_class_id>,
};

static const JSCFunctionListEntry js_gainnode_funcs[] = {
  JS_CGETSET_DEF("gain", js_gain_get_gain, NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "GainNode", JS_PROP_CONFIGURABLE),
};

/* ---------- BiquadFilterNode ---------- */

static lab::FilterType
parse_filter_type(const char* s) {
  if(!s)
    return lab::FilterType::LOWPASS;
  if(!strcmp(s, "lowpass"))
    return lab::FilterType::LOWPASS;
  if(!strcmp(s, "highpass"))
    return lab::FilterType::HIGHPASS;
  if(!strcmp(s, "bandpass"))
    return lab::FilterType::BANDPASS;
  if(!strcmp(s, "lowshelf"))
    return lab::FilterType::LOWSHELF;
  if(!strcmp(s, "highshelf"))
    return lab::FilterType::HIGHSHELF;
  if(!strcmp(s, "peaking"))
    return lab::FilterType::PEAKING;
  if(!strcmp(s, "notch"))
    return lab::FilterType::NOTCH;
  if(!strcmp(s, "allpass"))
    return lab::FilterType::ALLPASS;
  return lab::FilterType::LOWPASS;
}

static const char*
filter_type_to_string(lab::FilterType t) {
  switch(t) {
    case lab::FilterType::LOWPASS: return "lowpass";
    case lab::FilterType::HIGHPASS: return "highpass";
    case lab::FilterType::BANDPASS: return "bandpass";
    case lab::FilterType::LOWSHELF: return "lowshelf";
    case lab::FilterType::HIGHSHELF: return "highshelf";
    case lab::FilterType::PEAKING: return "peaking";
    case lab::FilterType::NOTCH: return "notch";
    case lab::FilterType::ALLPASS: return "allpass";
    default: return "lowpass";
  }
}

static JSValue
js_biquadfilter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "BiquadFilterNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;
  auto bfn = std::make_shared<lab::BiquadFilterNode>(*ac);

  if(argc > 1 && JS_IsObject(argv[1])) {
    const char* s = nullptr;
    int r;
    float f = 0;

    if((r = qjsx::option(ctx, argv[1], "type", s)) < 0)
      return JS_EXCEPTION;
    if(r > 0 && s) {
      bfn->setType(parse_filter_type(s));
      qjsx::release(ctx, s);
    }

    if((r = qjsx::option(ctx, argv[1], "frequency", f)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      bfn->frequency()->setValue(f);

    f = 0;
    if((r = qjsx::option(ctx, argv[1], "Q", f)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      bfn->q()->setValue(f);

    f = 0;
    if((r = qjsx::option(ctx, argv[1], "detune", f)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      bfn->detune()->setValue(f);

    f = 0;
    if((r = qjsx::option(ctx, argv[1], "gain", f)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      bfn->gain()->setValue(f);
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_biquadfilternode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(bfn), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

enum {
  BQ_PROP_TYPE,
  BQ_PROP_FREQUENCY,
  BQ_PROP_Q,
  BQ_PROP_DETUNE,
  BQ_PROP_GAIN,
};

static JSValue
js_biquadfilter_get(JSContext* ctx, JSValueConst this_val, int magic) {
  std::shared_ptr<lab::BiquadFilterNode> f;

  if(node_as(ctx, this_val, f))
    return JS_EXCEPTION;

  switch(magic) {
    case BQ_PROP_TYPE: return JS_NewString(ctx, filter_type_to_string(f->type()));
    case BQ_PROP_FREQUENCY: return make_audio_param_js(ctx, f->frequency());
    case BQ_PROP_Q: return make_audio_param_js(ctx, f->q());
    case BQ_PROP_DETUNE: return make_audio_param_js(ctx, f->detune());
    case BQ_PROP_GAIN: return make_audio_param_js(ctx, f->gain());
  }
  return JS_UNDEFINED;
}

static JSValue
js_biquadfilter_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  std::shared_ptr<lab::BiquadFilterNode> f;

  if(node_as(ctx, this_val, f))
    return JS_EXCEPTION;

  if(magic == BQ_PROP_TYPE) {
    const char* s;
    if((s = JS_ToCString(ctx, value))) {
      f->setType(parse_filter_type(s));
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSClassDef js_biquadfilternode_class = {
  .class_name = "BiquadFilterNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_biquadfilternode_class_id>,
};

static const JSCFunctionListEntry js_biquadfilternode_funcs[] = {
  JS_CGETSET_MAGIC_DEF("type", js_biquadfilter_get, js_biquadfilter_set, BQ_PROP_TYPE),
  JS_CGETSET_MAGIC_DEF("frequency", js_biquadfilter_get, 0, BQ_PROP_FREQUENCY),
  JS_CGETSET_MAGIC_DEF("Q", js_biquadfilter_get, 0, BQ_PROP_Q),
  JS_CGETSET_MAGIC_DEF("detune", js_biquadfilter_get, 0, BQ_PROP_DETUNE),
  JS_CGETSET_MAGIC_DEF("gain", js_biquadfilter_get, 0, BQ_PROP_GAIN),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "BiquadFilterNode", JS_PROP_CONFIGURABLE),
};

/* ---------- AudioParam ---------- */

static JSValue
js_audioparam_get_value(JSContext* ctx, JSValueConst this_val) {
  JsAudioParam* w;
  if(!(w = qjsx::self<JsAudioParam>(ctx, this_val, js_audioparam_class_id)))
    return JS_EXCEPTION;
  return JS_NewFloat64(ctx, w->param->value());
}

static JSValue
js_audioparam_set_value(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  JsAudioParam* w;
  if(!(w = qjsx::self<JsAudioParam>(ctx, this_val, js_audioparam_class_id)))
    return JS_EXCEPTION;
  double f = 0;
  if(qjsx::value(ctx, value, f))
    return JS_EXCEPTION;
  w->param->setValue((float)f);

  /* ConstantSourceNode renders the smoothed value, which would glide */
  if(w->param->name() == "offset")
    w->param->resetSmoothedValue();

  return JS_UNDEFINED;
}

enum {
  AP_METHOD_SET_VALUE_AT_TIME,
  AP_METHOD_LINEAR_RAMP,
  AP_METHOD_EXPONENTIAL_RAMP,
  AP_METHOD_SET_TARGET_AT_TIME,
  AP_METHOD_CANCEL_SCHEDULED,
};

static JSValue
js_audioparam_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JsAudioParam* w;
  if(!(w = qjsx::self<JsAudioParam>(ctx, this_val, js_audioparam_class_id)))
    return JS_EXCEPTION;

  double a = 0, b = 0, c = 0;
  switch(magic) {
    case AP_METHOD_CANCEL_SCHEDULED: {
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "cancelScheduledValues requires(startTime)");
      if(qjsx::value(ctx, argv[0], a))
        return JS_EXCEPTION;
      w->param->cancelScheduledValues((float)a);
      break;
    }
    case AP_METHOD_SET_VALUE_AT_TIME:
    case AP_METHOD_LINEAR_RAMP:
    case AP_METHOD_EXPONENTIAL_RAMP: {
      if(argc < 2)
        return JS_ThrowTypeError(ctx, "method requires(value, time)");
      if(qjsx::value(ctx, argv[0], a))
        return JS_EXCEPTION;
      if(qjsx::value(ctx, argv[1], b))
        return JS_EXCEPTION;
      if(magic == AP_METHOD_SET_VALUE_AT_TIME)
        w->param->setValueAtTime((float)a, (float)b);
      else if(magic == AP_METHOD_LINEAR_RAMP)
        w->param->linearRampToValueAtTime((float)a, (float)b);
      else
        w->param->exponentialRampToValueAtTime((float)a, (float)b);
      break;
    }
    case AP_METHOD_SET_TARGET_AT_TIME: {
      if(argc < 3)
        return JS_ThrowTypeError(ctx, "setTargetAtTime requires(target, time, timeConstant)");
      if(qjsx::value(ctx, argv[0], a))
        return JS_EXCEPTION;
      if(qjsx::value(ctx, argv[1], b))
        return JS_EXCEPTION;
      if(qjsx::value(ctx, argv[2], c))
        return JS_EXCEPTION;
      w->param->setTargetAtTime((float)a, (float)b, (float)c);
      break;
    }
  }
  return JS_DupValue(ctx, this_val);
}

enum {
  AP_PROP_NAME,
  AP_PROP_MIN,
  AP_PROP_MAX,
  AP_PROP_DEFAULT,
};

static JSValue
js_audioparam_get_meta(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioParam* w;
  if(!(w = qjsx::self<JsAudioParam>(ctx, this_val, js_audioparam_class_id)))
    return JS_EXCEPTION;
  switch(magic) {
    case AP_PROP_NAME: return JS_NewString(ctx, w->param->name().c_str());
    case AP_PROP_MIN: return JS_NewFloat64(ctx, w->param->minValue());
    case AP_PROP_MAX: return JS_NewFloat64(ctx, w->param->maxValue());
    case AP_PROP_DEFAULT: {
      JSValue d;
      if(JS_IsNumber(d = JS_GetPropertyStr(ctx, this_val, "__defaultValue")))
        return d;
      JS_FreeValue(ctx, d);
      return JS_NewFloat64(ctx, w->param->defaultValue());
    }
  }
  return JS_UNDEFINED;
}

static JSClassDef js_audioparam_class = {
  .class_name = "AudioParam",
  .finalizer = qjsx::finalize<JsAudioParam, js_audioparam_class_id>,
};

static const JSCFunctionListEntry js_audioparam_funcs[] = {
  JS_CGETSET_DEF("value", js_audioparam_get_value, js_audioparam_set_value),
  JS_CGETSET_MAGIC_DEF("name", js_audioparam_get_meta, 0, AP_PROP_NAME),
  JS_CGETSET_MAGIC_DEF("minValue", js_audioparam_get_meta, 0, AP_PROP_MIN),
  JS_CGETSET_MAGIC_DEF("maxValue", js_audioparam_get_meta, 0, AP_PROP_MAX),
  JS_CGETSET_MAGIC_DEF("defaultValue", js_audioparam_get_meta, 0, AP_PROP_DEFAULT),
  JS_CFUNC_MAGIC_DEF("setValueAtTime", 2, js_audioparam_method, AP_METHOD_SET_VALUE_AT_TIME),
  JS_CFUNC_MAGIC_DEF("linearRampToValueAtTime", 2, js_audioparam_method, AP_METHOD_LINEAR_RAMP),
  JS_CFUNC_MAGIC_DEF("exponentialRampToValueAtTime", 2, js_audioparam_method, AP_METHOD_EXPONENTIAL_RAMP),
  JS_CFUNC_MAGIC_DEF("setTargetAtTime", 3, js_audioparam_method, AP_METHOD_SET_TARGET_AT_TIME),
  JS_CFUNC_MAGIC_DEF("cancelScheduledValues", 1, js_audioparam_method, AP_METHOD_CANCEL_SCHEDULED),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioParam", JS_PROP_CONFIGURABLE),
};

/* ---------- AudioListener(kept minimal) ---------- */

static JSValue
js_audiolistener_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  AudioListenerPtr al(std::make_shared<lab::AudioListener>());
  JSValue obj;
  if(JS_IsException(obj = qjsx::wrap<AudioListenerPtr>(ctx, new_target, js_audiolistener_class_id, std::move(al))))
    return obj;
  return obj;
}

static JSClassDef js_audiolistener_class = {
  .class_name = "AudioListener",
  .finalizer = qjsx::finalize<AudioListenerPtr, js_audiolistener_class_id>,
};

static const JSCFunctionListEntry js_audiolistener_funcs[] = {
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioListener", JS_PROP_CONFIGURABLE),
};

/* ---------- AudioDevice(kept) ---------- */

static JSValue
js_audiodevice_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  AudioDevicePtr ad;
  /* RtAudio throws when the machine has no audio device; uncaught it aborts the process */
  try {
    auto cfg = get_default_device_config();
    ad = std::make_shared<lab::AudioDevice_RtAudio>(cfg.first, cfg.second);
  } catch(const std::exception& e) {
    return JS_ThrowInternalError(ctx, "AudioDevice: %s", e.what());
  }
  JSValue obj;
  if(JS_IsException(obj = qjsx::wrap<AudioDevicePtr>(ctx, new_target, js_audiodevice_class_id, std::move(ad))))
    return obj;
  return obj;
}

enum { DEVICE_DESTINATION_NODE };

static JSValue
js_audiodevice_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  AudioDevicePtr* sad;
  if(!(sad = qjsx::self<AudioDevicePtr>(ctx, this_val, js_audiodevice_class_id)))
    return JS_EXCEPTION;
  if(magic == DEVICE_DESTINATION_NODE) {
    JsAudioNode* w;
    if(!(w = qjsx::self<JsAudioNode>(ctx, value, js_audiodestinationnode_class_id)))
      return JS_ThrowInternalError(ctx, "value must be AudioDestinationNode");
    auto dest = std::dynamic_pointer_cast<lab::AudioDestinationNode>(w->node);
    if(!dest)
      return JS_ThrowInternalError(ctx, "value must be AudioDestinationNode");
    (*sad)->setDestinationNode(dest);
  }
  return JS_UNDEFINED;
}

static JSClassDef js_audiodevice_class = {
  .class_name = "AudioDevice",
  .finalizer = qjsx::finalize<AudioDevicePtr, js_audiodevice_class_id>,
};

static const JSCFunctionListEntry js_audiodevice_funcs[] = {
  JS_CGETSET_MAGIC_DEF("destinationNode", 0, js_audiodevice_set, DEVICE_DESTINATION_NODE),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioDevice", JS_PROP_CONFIGURABLE),
};

/* ---------- AudioBuffer ---------- */

enum {
  AB_PROP_DURATION,
  AB_PROP_SAMPLERATE,
  AB_PROP_NUMCHANNELS,
  AB_PROP_LENGTH,
};

static JSValue
js_audiobuffer_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioBuffer* w;
  if(!(w = qjsx::self<JsAudioBuffer>(ctx, this_val, js_audiobuffer_class_id)) || !w->bus)
    return JS_EXCEPTION;
  switch(magic) {
    case AB_PROP_DURATION: return JS_NewFloat64(ctx, double(w->bus->length()) / w->bus->sampleRate());
    case AB_PROP_SAMPLERATE: return JS_NewFloat64(ctx, w->bus->sampleRate());
    case AB_PROP_NUMCHANNELS: return JS_NewInt32(ctx, w->bus->numberOfChannels());
    case AB_PROP_LENGTH: return JS_NewInt32(ctx, w->bus->length());
  }
  return JS_UNDEFINED;
}

static JSValue
js_audiobuffer_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1 || !JS_IsObject(argv[0]))
    return JS_ThrowTypeError(ctx, "AudioBuffer requires {numberOfChannels, length, sampleRate}");

  int32_t numberOfChannels = 1, length = 0;
  double sampleRate = 44100;

  qjsx::option(ctx, argv[0], "numberOfChannels", numberOfChannels);
  int r;
  if((r = qjsx::option(ctx, argv[0], "length", length)) <= 0)
    return JS_ThrowTypeError(ctx, "AudioBuffer requires length");
  qjsx::option(ctx, argv[0], "sampleRate", sampleRate);

  if(length <= 0)
    return JS_ThrowTypeError(ctx, "AudioBuffer requires a positive length");
  if(numberOfChannels <= 0)
    return JS_ThrowTypeError(ctx, "AudioBuffer requires numberOfChannels >= 1");

  auto bus = std::make_shared<lab::AudioBus>(numberOfChannels, length, true);
  bus->setSampleRate(static_cast<float>(sampleRate));
  return make_audio_buffer_js(ctx, bus);
}

enum {
  AB_METHOD_GET_CHANNEL_DATA,
  AB_METHOD_COPY_TO_CHANNEL,
  AB_METHOD_COPY_FROM_CHANNEL,
};

static JSValue
js_audiobuffer_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JsAudioBuffer* w;
  if(!(w = qjsx::self<JsAudioBuffer>(ctx, this_val, js_audiobuffer_class_id)) || !w->bus)
    return JS_EXCEPTION;

  switch(magic) {
    case AB_METHOD_GET_CHANNEL_DATA: {
      // getChannelData(channel)
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "channel index required");
      int32_t channel = 0;
      if(qjsx::value(ctx, argv[0], channel))
        return JS_EXCEPTION;
      if(channel < 0 || channel >= w->bus->numberOfChannels())
        return JS_ThrowRangeError(ctx, "channel index out of range");
      lab::AudioChannel* ch = w->bus->channel(channel);
      return qjsx::view_array(ctx, ch->mutableData(), ch->length(), w->bus);
    }

    case AB_METHOD_COPY_TO_CHANNEL: {
      // copyToChannel(source, channelNumber, startInChannel = 0)
      if(argc < 2)
        return JS_ThrowTypeError(ctx, "copyToChannel requires(source, channelNumber)");
      int32_t channel = 0;
      if(qjsx::value(ctx, argv[1], channel))
        return JS_EXCEPTION;
      if(channel < 0 || channel >= w->bus->numberOfChannels())
        return JS_ThrowRangeError(ctx, "channel index out of range");
      lab::AudioChannel* ch = w->bus->channel(channel);
      std::vector<float> src;
      if(read_float_array(ctx, argv[0], src) != 0)
        return JS_ThrowTypeError(ctx, "source must be a Float32Array or array-like");
      int32_t startInChannel = 0;
      if(argc > 2 && qjsx::value(ctx, argv[2], startInChannel))
        return JS_EXCEPTION;
      if(startInChannel < 0 || startInChannel > ch->length())
        return JS_ThrowRangeError(ctx, "startInChannel out of range");
      size_t count = std::min(src.size(), size_t(ch->length() - startInChannel));
      memcpy(ch->mutableData() + startInChannel, src.data(), count * sizeof(float));
      return JS_UNDEFINED;
    }

    case AB_METHOD_COPY_FROM_CHANNEL: {
      // copyFromChannel(destination, channelNumber, startInChannel = 0)
      if(argc < 2)
        return JS_ThrowTypeError(ctx, "copyFromChannel requires(destination, channelNumber)");
      int32_t channel = 0;
      if(qjsx::value(ctx, argv[1], channel))
        return JS_EXCEPTION;
      if(channel < 0 || channel >= w->bus->numberOfChannels())
        return JS_ThrowRangeError(ctx, "channel index out of range");
      lab::AudioChannel* ch = w->bus->channel(channel);
      qjsx::array_view<float> dest;
      if(qjsx::get_array(ctx, argv[0], dest))
        return JS_EXCEPTION;
      int32_t startInChannel = 0;
      if(argc > 2 && qjsx::value(ctx, argv[2], startInChannel))
        return JS_EXCEPTION;
      if(startInChannel < 0 || startInChannel > ch->length())
        return JS_ThrowRangeError(ctx, "startInChannel out of range");
      size_t count = std::min(dest.size, size_t(ch->length() - startInChannel));
      std::copy_n(ch->data() + startInChannel, count, dest.begin());
      return JS_UNDEFINED;
    }
  }
  return JS_UNDEFINED;
}

static JSValue
js_audiobuffer_write_wav(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioBuffer* w;
  if(!(w = qjsx::self<JsAudioBuffer>(ctx, this_val, js_audiobuffer_class_id)) || !w->bus)
    return JS_EXCEPTION;
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "writeToWav requires a file path");
  const char* path;
  if(!(path = JS_ToCString(ctx, argv[0])))
    return JS_EXCEPTION;
  bool mixToMono = false;
      if(argc > 1 && qjsx::value(ctx, argv[1], mixToMono))
        return JS_EXCEPTION;
  bool ok = write_bus_to_wav(w->bus.get(), path, mixToMono);
  JS_FreeCString(ctx, path);
  if(!ok)
    return JS_ThrowInternalError(ctx, "writeToWav: failed to write file");
  return JS_UNDEFINED;
}

static JSClassDef js_audiobuffer_class = {
  .class_name = "AudioBuffer",
  .finalizer = qjsx::finalize<JsAudioBuffer, js_audiobuffer_class_id>,
};

static const JSCFunctionListEntry js_audiobuffer_funcs[] = {
  JS_CGETSET_MAGIC_DEF("duration", js_audiobuffer_get, 0, AB_PROP_DURATION),
  JS_CGETSET_MAGIC_DEF("sampleRate", js_audiobuffer_get, 0, AB_PROP_SAMPLERATE),
  JS_CGETSET_MAGIC_DEF("numberOfChannels", js_audiobuffer_get, 0, AB_PROP_NUMCHANNELS),
  JS_CGETSET_MAGIC_DEF("length", js_audiobuffer_get, 0, AB_PROP_LENGTH),
  JS_CFUNC_MAGIC_DEF("getChannelData", 1, js_audiobuffer_method, AB_METHOD_GET_CHANNEL_DATA),
  JS_CFUNC_MAGIC_DEF("copyToChannel", 2, js_audiobuffer_method, AB_METHOD_COPY_TO_CHANNEL),
  JS_CFUNC_MAGIC_DEF("copyFromChannel", 2, js_audiobuffer_method, AB_METHOD_COPY_FROM_CHANNEL),
  JS_CFUNC_DEF("writeToWav", 1, js_audiobuffer_write_wav),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioBuffer", JS_PROP_CONFIGURABLE),
};

/* ---------- AudioBufferSourceNode(lab::SampledAudioNode) ---------- */

/* loop flag, kept in a hidden own property: the `loop` accessor must not
 * read its own name, that recurses and leaves a pending exception */
static bool
absource_load_loop(JSContext* ctx, JSValueConst obj) {
  JSValue v = JS_GetPropertyStr(ctx, obj, "__loop");
  bool loop = JS_ToBool(ctx, v) > 0;

  JS_FreeValue(ctx, v);
  return loop;
}

static void
absource_store_loop(JSContext* ctx, JSValueConst obj, bool loop) {
  JS_DefinePropertyValueStr(ctx, obj, "__loop", loop ? JS_TRUE : JS_FALSE, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
}

static JSValue
js_absource_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "AudioBufferSourceNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;

  auto src = std::make_shared<lab::SampledAudioNode>(*ac);

  bool wantLoop = false;
  JSValue bufval = JS_UNDEFINED;
  if(argc > 1 && JS_IsObject(argv[1])) {
    int r;
    double d = 0;

    bufval = JS_GetPropertyStr(ctx, argv[1], "buffer");

    if((r = qjsx::option(ctx, argv[1], "loop", wantLoop)) < 0)
      return JS_EXCEPTION;

    if((r = qjsx::option(ctx, argv[1], "playbackRate", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      src->playbackRate()->setValue((float)d);

    d = 0;
    if((r = qjsx::option(ctx, argv[1], "detune", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      src->detune()->setValue((float)d);
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_audiobuffersourcenode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(src), ac })
     )) {
    JS_FreeValue(ctx, bufval);
    return obj;
  }
  if(!JS_IsUndefined(bufval) && JS_SetPropertyStr(ctx, obj, "buffer", bufval) < 0) {
    JS_FreeValue(ctx, obj);
    return JS_EXCEPTION;
  }
  if(wantLoop)
    absource_store_loop(ctx, obj, true);
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_absource_start(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  std::shared_ptr<lab::SampledAudioNode> src;

  if(node_as(ctx, this_val, src))
    return JS_EXCEPTION;

  double when = 0, offset = 0;
  if(argc > 0 && qjsx::value(ctx, argv[0], when))
    return JS_EXCEPTION;
  if(argc > 1 && qjsx::value(ctx, argv[1], offset))
    return JS_EXCEPTION;

  if(src->getBus() && ended_started(ctx, this_val))
    return JS_EXCEPTION;
  bool wantLoop = absource_load_loop(ctx, this_val);
  int loopCount = wantLoop ? -1 : 0;

  if(offset > 0)
    src->start(engine_when(*src, when), (float)offset, loopCount);
  else
    src->start(engine_when(*src, when), loopCount);
  return JS_UNDEFINED;
}

enum {
  ABSRC_PROP_PLAYBACKRATE,
  ABSRC_PROP_DETUNE,
};

static JSValue
js_absource_get(JSContext* ctx, JSValueConst this_val, int magic) {
  std::shared_ptr<lab::SampledAudioNode> src;

  if(node_as(ctx, this_val, src))
    return JS_EXCEPTION;

  switch(magic) {
    case ABSRC_PROP_PLAYBACKRATE: return make_audio_param_js(ctx, src->playbackRate());
    case ABSRC_PROP_DETUNE: return make_audio_param_js(ctx, src->detune());
  }
  return JS_UNDEFINED;
}

/* buffer: the AudioBuffer being played; the JS object is kept in __buffer so the getter returns the same one.
 *
 * ```js
 * src.buffer = ctx.createBuffer(1, 128, 44100);
 * src.buffer = null;
 * ```
 *
 * throws TypeError for a value that is not an AudioBuffer
 */
static JSValue
js_absource_get_buffer(JSContext* ctx, JSValueConst this_val) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_audiobuffersourcenode_class_id))
    return JS_EXCEPTION;

  JSValue buf = JS_GetPropertyStr(ctx, this_val, "__buffer");
  return JS_IsUndefined(buf) ? JS_NULL : buf;
}

static JSValue
js_absource_set_buffer(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::SampledAudioNode> src;
  JsAudioBuffer* ab = nullptr;

  if(node_as(ctx, this_val, src))
    return JS_EXCEPTION;

  if(!JS_IsNull(value) && !JS_IsUndefined(value) &&
     !(ab = qjsx::self<JsAudioBuffer>(ctx, value, js_audiobuffer_class_id)))
    return JS_EXCEPTION;

  src->setBus(ab ? ab->bus : nullptr);
  JS_DefinePropertyValueStr(ctx, this_val, "__buffer", ab ? JS_DupValue(ctx, value) : JS_NULL, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
  return JS_UNDEFINED;
}

static JSClassDef js_audiobuffersourcenode_class = {
  .class_name = "AudioBufferSourceNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_audiobuffersourcenode_class_id>,
};

enum {
  ABSRC_PROP_LOOP,
};

static JSValue
js_absource_get_loop(JSContext* ctx, JSValueConst this_val) {
  return absource_load_loop(ctx, this_val) ? JS_TRUE : JS_FALSE;
}

static JSValue
js_absource_set_loop(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  bool loop;
  if(qjsx::value(ctx, value, loop))
    return JS_EXCEPTION;
  absource_store_loop(ctx, this_val, loop);
  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_audiobuffersourcenode_funcs[] = {
  JS_CFUNC_DEF("start", 0, js_absource_start),
  JS_CGETSET_DEF("buffer", js_absource_get_buffer, js_absource_set_buffer),
  JS_CGETSET_MAGIC_DEF("playbackRate", js_absource_get, 0, ABSRC_PROP_PLAYBACKRATE),
  JS_CGETSET_MAGIC_DEF("detune", js_absource_get, 0, ABSRC_PROP_DETUNE),
  JS_CGETSET_DEF("loop", js_absource_get_loop, js_absource_set_loop),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioBufferSourceNode", JS_PROP_CONFIGURABLE),
};

/* ---------- NoiseNode ---------- */

static lab::NoiseNode::NoiseType
parse_noise_type(const char* s) {
  if(!s)
    return lab::NoiseNode::WHITE;
  if(!strcmp(s, "white"))
    return lab::NoiseNode::WHITE;
  if(!strcmp(s, "pink"))
    return lab::NoiseNode::PINK;
  if(!strcmp(s, "brown"))
    return lab::NoiseNode::BROWN;
  return lab::NoiseNode::WHITE;
}

static const char*
noise_type_to_string(lab::NoiseNode::NoiseType t) {
  switch(t) {
    case lab::NoiseNode::PINK: return "pink";
    case lab::NoiseNode::BROWN: return "brown";
    case lab::NoiseNode::WHITE:
    default: return "white";
  }
}

static JSValue
js_noise_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "NoiseNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;
  auto n = std::make_shared<lab::NoiseNode>(*ac);

  if(argc > 1 && JS_IsObject(argv[1])) {
    const char* s = nullptr;
    int r;
    if((r = qjsx::option(ctx, argv[1], "type", s)) < 0)
      return JS_EXCEPTION;
    if(r > 0 && s) {
      n->setType(parse_noise_type(s));
      qjsx::release(ctx, s);
    }
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_noisenode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(n), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_noise_get_type(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::NoiseNode> n;

  if(node_as(ctx, this_val, n))
    return JS_EXCEPTION;

  return JS_NewString(ctx, noise_type_to_string(n->type()));
}

static JSValue
js_noise_set_type(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::NoiseNode> n;

  if(node_as(ctx, this_val, n))
    return JS_EXCEPTION;

  const char* s = nullptr;
  if(qjsx::value(ctx, value, s))
    return JS_EXCEPTION;
  n->setType(parse_noise_type(s));
  qjsx::release(ctx, s);
  return JS_UNDEFINED;
}

static JSClassDef js_noisenode_class = {
  .class_name = "NoiseNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_noisenode_class_id>,
};

static const JSCFunctionListEntry js_noisenode_funcs[] = {
  JS_CGETSET_DEF("type", js_noise_get_type, js_noise_set_type),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "NoiseNode", JS_PROP_CONFIGURABLE),
};

/* ---------- AudioSetting(delayTime shim) ---------- */

static JSValue
js_audiosetting_get_value(JSContext* ctx, JSValueConst this_val) {
  JsAudioSetting* w;
  if(!(w = qjsx::self<JsAudioSetting>(ctx, this_val, js_audiosetting_class_id)) || !w->setting)
    return JS_EXCEPTION;
  return JS_NewFloat64(ctx, w->setting->valueFloat());
}

static JSValue
js_audiosetting_set_value(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  JsAudioSetting* w;
  if(!(w = qjsx::self<JsAudioSetting>(ctx, this_val, js_audiosetting_class_id)) || !w->setting)
    return JS_EXCEPTION;
  double d = 0;
  if(qjsx::value(ctx, value, d))
    return JS_EXCEPTION;
  w->setting->setFloat(static_cast<float>(d));
  return JS_UNDEFINED;
}

// All AudioParam-like methods collapse to immediate setFloat. AudioSetting
// has no scheduler in lab, so the time arg is ignored. This keeps scripts
// that use setValueAtTime / linearRamp on DelayNode.delayTime running cleanly
// in qjs even though they only get the final value, not a smooth ramp.
static JSValue
js_audiosetting_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioSetting* w;
  if(!(w = qjsx::self<JsAudioSetting>(ctx, this_val, js_audiosetting_class_id)) || !w->setting)
    return JS_EXCEPTION;
  if(argc < 1)
    return JS_DupValue(ctx, this_val);
  double d = 0;
  if(qjsx::value(ctx, argv[0], d))
    return JS_EXCEPTION;
  w->setting->setFloat(static_cast<float>(d));
  return JS_DupValue(ctx, this_val);
}

static JSClassDef js_audiosetting_class = {
  .class_name = "AudioParam",
  .finalizer = qjsx::finalize<JsAudioSetting, js_audiosetting_class_id>,
};

static const JSCFunctionListEntry js_audiosetting_funcs[] = {
  JS_CGETSET_DEF("value", js_audiosetting_get_value, js_audiosetting_set_value),
  JS_CFUNC_DEF("setValueAtTime", 2, js_audiosetting_method),
  JS_CFUNC_DEF("linearRampToValueAtTime", 2, js_audiosetting_method),
  JS_CFUNC_DEF("exponentialRampToValueAtTime", 2, js_audiosetting_method),
  JS_CFUNC_DEF("setTargetAtTime", 3, js_audiosetting_method),
  JS_CFUNC_DEF("cancelScheduledValues", 1, js_audiosetting_method),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioParam", JS_PROP_CONFIGURABLE),
};

/* ---------- DelayNode ---------- */

static JSValue
js_delay_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "DelayNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;

  double maxDelay = 2.0;
  double initialDelay = 0.0;
  bool haveInitial = false;
  if(argc > 1 && JS_IsObject(argv[1])) {
    int r;
    if((r = qjsx::option(ctx, argv[1], "maxDelayTime", maxDelay)) < 0)
      return JS_EXCEPTION;
    if((r = qjsx::option(ctx, argv[1], "delayTime", initialDelay)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      haveInitial = true;
  }

  auto d = std::make_shared<lab::DelayNode>(*ac, maxDelay);

  if(haveInitial)
    d->delayTime()->setFloat(static_cast<float>(initialDelay));

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_delaynode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(d), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_delay_get_delaytime(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::DelayNode> d;

  if(node_as(ctx, this_val, d))
    return JS_EXCEPTION;

  return make_audio_setting_js(ctx, d->delayTime());
}

static JSClassDef js_delaynode_class = {
  .class_name = "DelayNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_delaynode_class_id>,
};

static const JSCFunctionListEntry js_delaynode_funcs[] = {
  JS_CGETSET_DEF("delayTime", js_delay_get_delaytime, NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "DelayNode", JS_PROP_CONFIGURABLE),
};

/* ---------- IIRFilterNode ---------- */

static JSValue
js_iirfilter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 2 || !JS_IsObject(argv[1]))
    return JS_ThrowTypeError(ctx, "IIRFilterNode requires(context, {feedforward, feedback})");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;

  std::vector<double> coeffs[2];
  const char* keys[2] = { "feedforward", "feedback" };
  for(int i = 0; i < 2; i++) {
    JSValue v = JS_GetPropertyStr(ctx, argv[1], keys[i]);
    int err = qjsx::read_array(ctx, v, coeffs[i]);
    JS_FreeValue(ctx, v);
    if(err)
      return JS_EXCEPTION;
  }

  std::shared_ptr<lab::IIRFilterNode> f;
  try {
    f = std::make_shared<lab::IIRFilterNode>(*ac, coeffs[0], coeffs[1]);
  } catch(const std::invalid_argument& e) {
    return JS_ThrowRangeError(ctx, "%s", e.what());
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_iirfilternode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(f), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_iirfilter_get_frequency_response(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  std::shared_ptr<lab::IIRFilterNode> f;
  JsAudioNode* w;

  if(node_as(ctx, this_val, f, &w))
    return JS_EXCEPTION;

  if(argc < 3)
    return JS_ThrowTypeError(ctx, "getFrequencyResponse requires(frequencyHz, magResponse, phaseResponse)");

  qjsx::array_view<float> freq, mag, phase;
  if(qjsx::get_array(ctx, argv[0], freq) || qjsx::get_array(ctx, argv[1], mag) || qjsx::get_array(ctx, argv[2], phase))
    return JS_EXCEPTION;

  size_t n = std::min({ freq.size, mag.size, phase.size });
  std::vector<float> hz(freq.begin(), freq.begin() + n), m(n), p(n);
  {
    lab::ContextRenderLock rLock(w->ctx.get(), "IIRFilterNode.getFrequencyResponse");
    f->getFrequencyResponse(rLock, hz, m, p);
  }
  std::copy(m.begin(), m.end(), mag.begin());
  std::copy(p.begin(), p.end(), phase.begin());
  return JS_UNDEFINED;
}

static JSClassDef js_iirfilternode_class = {
  .class_name = "IIRFilterNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_iirfilternode_class_id>,
};

static const JSCFunctionListEntry js_iirfilternode_funcs[] = {
  JS_CFUNC_DEF("getFrequencyResponse", 3, js_iirfilter_get_frequency_response),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "IIRFilterNode", JS_PROP_CONFIGURABLE),
};

/* ---------- WaveShaperNode ---------- */

static lab::OverSampleType
parse_oversample(const char* s) {
  if(!s)
    return lab::OverSampleType::NONE;
  if(!strcmp(s, "none"))
    return lab::OverSampleType::NONE;
  if(!strcmp(s, "2x"))
    return lab::OverSampleType::_2X;
  if(!strcmp(s, "4x"))
    return lab::OverSampleType::_4X;
  return lab::OverSampleType::NONE;
}

static const char*
oversample_to_string(lab::OverSampleType t) {
  switch(t) {
    case lab::OverSampleType::_2X: return "2x";
    case lab::OverSampleType::_4X: return "4x";
    case lab::OverSampleType::NONE:
    default: return "none";
  }
}

static JSValue
js_waveshaper_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "WaveShaperNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;
  auto ws = std::make_shared<lab::WaveShaperNode>(*ac);

  if(argc > 1 && JS_IsObject(argv[1])) {
    JSValue v;
    if(!JS_IsUndefined(v = JS_GetPropertyStr(ctx, argv[1], "curve")) && !JS_IsNull(v)) {
      std::vector<float> curve;
      if(read_float_array(ctx, v, curve) == 0 && !curve.empty())
        ws->setCurve(curve);
    }
    JS_FreeValue(ctx, v);

    int r;
    const char* s = nullptr;
    if((r = qjsx::option(ctx, argv[1], "oversample", s)) < 0)
      return JS_EXCEPTION;
    if(r > 0) {
      ws->setOversample(parse_oversample(s));
      qjsx::release(ctx, s);
    }
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_waveshapernode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(ws), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_waveshaper_get_oversample(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::WaveShaperNode> ws;

  if(node_as(ctx, this_val, ws))
    return JS_EXCEPTION;

  return JS_NewString(ctx, oversample_to_string(ws->oversample()));
}

static JSValue
js_waveshaper_set_oversample(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::WaveShaperNode> ws;

  if(node_as(ctx, this_val, ws))
    return JS_EXCEPTION;

  const char* s = nullptr;
  if(qjsx::value(ctx, value, s))
    return JS_EXCEPTION;
  ws->setOversample(parse_oversample(s));
  qjsx::release(ctx, s);
  return JS_UNDEFINED;
}

static JSValue
js_waveshaper_set_curve(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::WaveShaperNode> ws;

  if(node_as(ctx, this_val, ws))
    return JS_EXCEPTION;

  std::vector<float> curve;
  if(read_float_array(ctx, value, curve) == 0 && !curve.empty())
    ws->setCurve(curve);
  return JS_UNDEFINED;
}

static JSClassDef js_waveshapernode_class = {
  .class_name = "WaveShaperNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_waveshapernode_class_id>,
};

static const JSCFunctionListEntry js_waveshapernode_funcs[] = {
  JS_CGETSET_DEF("oversample", js_waveshaper_get_oversample, js_waveshaper_set_oversample),
  JS_CGETSET_DEF("curve", NULL, js_waveshaper_set_curve),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "WaveShaperNode", JS_PROP_CONFIGURABLE),
};

/* ---------- StereoPannerNode ---------- */

static JSValue
js_stereopanner_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "StereoPannerNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;
  auto sp = std::make_shared<lab::StereoPannerNode>(*ac);

  /* LabSound starts pan at 0.5; Web Audio starts it at 0 (centre) */
  sp->pan()->setValue(0.f);

  if(argc > 1 && JS_IsObject(argv[1])) {
    double d = 0;
    int r;
    if((r = qjsx::option(ctx, argv[1], "pan", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      sp->pan()->setValue(static_cast<float>(d));
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_stereopannernode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(sp), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_stereopanner_get_pan(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::StereoPannerNode> sp;

  if(node_as(ctx, this_val, sp))
    return JS_EXCEPTION;

  /* LabSound's pan default is 0.5, Web Audio's is 0 */
  JSValue pan;
  if(!JS_IsException(pan = make_audio_param_js(ctx, sp->pan())))
    JS_DefinePropertyValueStr(ctx, pan, "__defaultValue", JS_NewFloat64(ctx, 0), 0);
  return pan;
}

static JSClassDef js_stereopannernode_class = {
  .class_name = "StereoPannerNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_stereopannernode_class_id>,
};

static const JSCFunctionListEntry js_stereopannernode_funcs[] = {
  JS_CGETSET_DEF("pan", js_stereopanner_get_pan, NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "StereoPannerNode", JS_PROP_CONFIGURABLE),
};

/* ---------- ChannelMergerNode ---------- */
/* Web Audio ChannelMergerNode: channel 0 of input i goes to output
   channel i. The input count is fixed at construction (1..32, default
   6), and channelCount is 1 in explicit channelCountMode. */

/* lab::ChannelMergerNode renders into output 0 but never adds it */
struct MergerNode : lab::ChannelMergerNode {
  MergerNode(lab::AudioContext& ac, int inputs) : lab::ChannelMergerNode(ac, inputs) {
    addOutput(std::unique_ptr<lab::AudioNodeOutput>(new lab::AudioNodeOutput(this, inputs)));
  }
};

static JSValue
js_channelmerger_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "ChannelMergerNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;

  int numberOfInputs = 6;
  if(argc > 1 && JS_IsObject(argv[1])) {
    double d = 0;
    int r;
    if((r = qjsx::option(ctx, argv[1], "numberOfInputs", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0) {
      if(d != (double)(int)d)
        return JS_ThrowRangeError(ctx, "ChannelMergerNode numberOfInputs must be an integer");
      numberOfInputs = (int)d;
    }
  }

  if(numberOfInputs < 1 || numberOfInputs > 32)
    return JS_ThrowRangeError(ctx, "ChannelMergerNode numberOfInputs must be in [1, 32]");

  auto cm = std::make_shared<MergerNode>(*ac, numberOfInputs);

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_channelmergernode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(cm), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_channelmerger_get_channelcount(JSContext* ctx, JSValueConst this_val) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelmergernode_class_id))
    return JS_EXCEPTION;
  return JS_NewInt32(ctx, 1);
}

static JSValue
js_channelmerger_set_channelcount(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelmergernode_class_id))
    return JS_EXCEPTION;
  return JS_ThrowTypeError(ctx, "channelCount is fixed at 1");
}

static JSValue
js_channelmerger_get_channelcountmode(JSContext* ctx, JSValueConst this_val) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelmergernode_class_id))
    return JS_EXCEPTION;
  return JS_NewString(ctx, "explicit");
}

static JSValue
js_channelmerger_set_channelcountmode(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelmergernode_class_id))
    return JS_EXCEPTION;
  return JS_ThrowTypeError(ctx, "channelCountMode is fixed at 'explicit'");
}

static JSClassDef js_channelmergernode_class = {
  .class_name = "ChannelMergerNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_channelmergernode_class_id>,
};

static const JSCFunctionListEntry js_channelmergernode_funcs[] = {
  JS_CGETSET_DEF("channelCount", js_channelmerger_get_channelcount, js_channelmerger_set_channelcount),
  JS_CGETSET_DEF("channelCountMode", js_channelmerger_get_channelcountmode, js_channelmerger_set_channelcountmode),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "ChannelMergerNode", JS_PROP_CONFIGURABLE),
};

/* ---------- ChannelSplitterNode ---------- */
/* ChannelSplitterNode: channel i of the input on mono output i.
 *
 * ```js
 * const split = new ChannelSplitterNode(ctx, { numberOfOutputs: 2 });
 * split.connect(gain, 1); // the second channel
 * ```
 *
 *   AudioContext  context                  the owning context
 *   number        options.numberOfOutputs  1 to 32, default 6
 *
 * throws RangeError for a count outside [1, 32].
 * channelCount, channelCountMode and channelInterpretation are fixed.
 */
static JSValue
js_channelsplitter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "ChannelSplitterNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;

  double d = 6;
  if(argc > 1 && JS_IsObject(argv[1]) && qjsx::option(ctx, argv[1], "numberOfOutputs", d) < 0)
    return JS_EXCEPTION;
  if(!(d >= 1 && d <= 32 && d == static_cast<int>(d)))
    return JS_ThrowRangeError(ctx, "ChannelSplitterNode numberOfOutputs must be an integer in [1, 32]");

  auto cs = std::make_shared<lab::ChannelSplitterNode>(*ac, static_cast<int>(d));

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_channelsplitternode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(cs), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

enum { CS_CHANNEL_COUNT, CS_CHANNEL_COUNT_MODE, CS_CHANNEL_INTERPRETATION };

static JSValue
js_channelsplitter_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioNode* w;
  if(!(w = qjsx::self<JsAudioNode>(ctx, this_val, js_channelsplitternode_class_id)))
    return JS_EXCEPTION;
  if(magic == CS_CHANNEL_COUNT)
    return JS_NewInt32(ctx, w->node->numberOfOutputs());
  return JS_NewString(ctx, magic == CS_CHANNEL_COUNT_MODE ? "explicit" : "discrete");
}

static JSValue
js_channelsplitter_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelsplitternode_class_id))
    return JS_EXCEPTION;
  return JS_ThrowTypeError(ctx, "the channel properties of a ChannelSplitterNode are fixed");
}

static JSClassDef js_channelsplitternode_class = {
  .class_name = "ChannelSplitterNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_channelsplitternode_class_id>,
};

static const JSCFunctionListEntry js_channelsplitternode_funcs[] = {
  JS_CGETSET_MAGIC_DEF("channelCount", js_channelsplitter_get, js_channelsplitter_set, CS_CHANNEL_COUNT),
  JS_CGETSET_MAGIC_DEF("channelCountMode", js_channelsplitter_get, js_channelsplitter_set, CS_CHANNEL_COUNT_MODE),
  JS_CGETSET_MAGIC_DEF("channelInterpretation", js_channelsplitter_get, js_channelsplitter_set, CS_CHANNEL_INTERPRETATION),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "ChannelSplitterNode", JS_PROP_CONFIGURABLE),
};

/* ---------- ConvolverNode ---------- */

static JSValue
js_convolver_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "ConvolverNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;
  auto conv = std::make_shared<lab::ConvolverNode>(*ac);

  if(argc > 1 && JS_IsObject(argv[1])) {
    JSValue v;
    if(JS_IsObject(v = JS_GetPropertyStr(ctx, argv[1], "buffer"))) {
      JsAudioBuffer* buf;
      if((buf = qjsx::self<JsAudioBuffer>(ctx, v, js_audiobuffer_class_id)) && buf->bus)
        conv->setImpulse(buf->bus);
    }
    JS_FreeValue(ctx, v);

    bool normalize = true;
    int r;
    if((r = qjsx::option(ctx, argv[1], "normalize", normalize)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      conv->setNormalize(normalize);
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_convolvernode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(conv), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_convolver_get_buffer(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::ConvolverNode> conv;
  std::shared_ptr<lab::AudioBus> impulse;

  if(node_as(ctx, this_val, conv))
    return JS_EXCEPTION;

  if(!(impulse = conv->getImpulse()))
    return JS_NULL;

  /* the AudioBuffer that was assigned, while the node still holds the impulse it made from it: c.buffer === ab
   * (setImpulse keeps its own copy, so the copy's address marks which impulse the kept wrapper belongs to;
   * kept as a BigInt, since Android tags heap pointers in the top byte and a Number loses those bits) */
  JSValue kept = JS_GetPropertyStr(ctx, this_val, "__buffer"), mark = JS_GetPropertyStr(ctx, this_val, "__bufferImpulse");
  int64_t at = 0;
  bool same = JS_IsObject(kept) && !JS_ToBigInt64(ctx, &at, mark) && static_cast<uint64_t>(at) == reinterpret_cast<uintptr_t>(impulse.get());

  JS_FreeValue(ctx, mark);
  if(same)
    return kept;
  JS_FreeValue(ctx, kept);
  return make_audio_buffer_js(ctx, impulse);
}

static JSValue
js_convolver_set_buffer(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::ConvolverNode> conv;

  if(node_as(ctx, this_val, conv))
    return JS_EXCEPTION;

  JsAudioBuffer* buf;
  if(!(buf = qjsx::self<JsAudioBuffer>(ctx, value, js_audiobuffer_class_id)))
    return JS_EXCEPTION;
  conv->setImpulse(buf->bus);
  JS_DefinePropertyValueStr(ctx, this_val, "__buffer", JS_DupValue(ctx, value), JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
  JS_DefinePropertyValueStr(ctx, this_val, "__bufferImpulse", JS_NewBigUint64(ctx, reinterpret_cast<uintptr_t>(conv->getImpulse().get())), JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
  return JS_UNDEFINED;
}

static JSValue
js_convolver_get_normalize(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::ConvolverNode> conv;

  if(node_as(ctx, this_val, conv))
    return JS_EXCEPTION;

  return JS_NewBool(ctx, conv->normalize());
}

static JSValue
js_convolver_set_normalize(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::ConvolverNode> conv;

  if(node_as(ctx, this_val, conv))
    return JS_EXCEPTION;

  bool normalize = false;
      if(qjsx::value(ctx, value, normalize))
        return JS_EXCEPTION;
      conv->setNormalize(normalize);
  return JS_UNDEFINED;
}

static JSClassDef js_convolvernode_class = {
  .class_name = "ConvolverNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_convolvernode_class_id>,
};

static const JSCFunctionListEntry js_convolvernode_funcs[] = {
  JS_CGETSET_DEF("buffer", js_convolver_get_buffer, js_convolver_set_buffer),
  JS_CGETSET_DEF("normalize", js_convolver_get_normalize, js_convolver_set_normalize),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "ConvolverNode", JS_PROP_CONFIGURABLE),
};

/* ---------- AnalyserNode ---------- */

/* js_analyser_fftsize: reads an fftSize, a power of two in [32, 32768].
 *
 * returns 0, or -1 with a RangeError (or the conversion's error) thrown
 */
static int
js_analyser_fftsize(JSContext* ctx, JSValueConst value, int32_t* out) {
  double d;

  if(JS_ToFloat64(ctx, &d, value))
    return -1;

  if(!(d >= 32 && d <= 32768) || d != (double)(int32_t)d || ((int32_t)d & ((int32_t)d - 1))) {
    JS_ThrowRangeError(ctx, "AnalyserNode.fftSize must be a power of two in [32, 32768]");
    return -1;
  }

  *out = (int32_t)d;
  return 0;
}

static JSValue
js_analyser_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "AnalyserNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;
  int32_t fftSize = -1;

  if(argc > 1 && JS_IsObject(argv[1])) {
    JSValue v;
    if(JS_IsException(v = JS_GetPropertyStr(ctx, argv[1], "fftSize")))
      return JS_EXCEPTION;
    int err = JS_IsUndefined(v) ? 0 : js_analyser_fftsize(ctx, v, &fftSize);
    JS_FreeValue(ctx, v);
    if(err)
      return JS_EXCEPTION;
  }

  auto an = fftSize == -1 ? std::make_shared<lab::AnalyserNode>(*ac) : std::make_shared<lab::AnalyserNode>(*ac, fftSize);

  if(argc > 1 && JS_IsObject(argv[1])) {
    double d = 0;
    int r;
    if((r = qjsx::option(ctx, argv[1], "minDecibels", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      an->setMinDecibels(d);

    d = 0;
    if((r = qjsx::option(ctx, argv[1], "maxDecibels", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      an->setMaxDecibels(d);

    d = 0;
    if((r = qjsx::option(ctx, argv[1], "smoothingTimeConstant", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0)
      an->setSmoothingTimeConstant(d);
  }

  // Per LabSound's AnalyserNode.h: an analyser not connected to destination
  // must be registered as an automatic pull node, or it never processes.
  ac->addAutomaticPullNode(an);

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_analysernode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(an), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

enum {
  AN_PROP_FFTSIZE,
  AN_PROP_FREQUENCYBINCOUNT,
  AN_PROP_MINDECIBELS,
  AN_PROP_MAXDECIBELS,
  AN_PROP_SMOOTHINGTIMECONSTANT,
};

static JSValue
js_analyser_get(JSContext* ctx, JSValueConst this_val, int magic) {
  std::shared_ptr<lab::AnalyserNode> an;

  if(node_as(ctx, this_val, an))
    return JS_EXCEPTION;

  switch(magic) {
    case AN_PROP_FFTSIZE: return JS_NewInt32(ctx, static_cast<int32_t>(an->fftSize()));
    case AN_PROP_FREQUENCYBINCOUNT: return JS_NewInt32(ctx, static_cast<int32_t>(an->frequencyBinCount()));
    case AN_PROP_MINDECIBELS: return JS_NewFloat64(ctx, an->minDecibels());
    case AN_PROP_MAXDECIBELS: return JS_NewFloat64(ctx, an->maxDecibels());
    case AN_PROP_SMOOTHINGTIMECONSTANT: return JS_NewFloat64(ctx, an->smoothingTimeConstant());
  }
  return JS_UNDEFINED;
}

static JSValue
js_analyser_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  std::shared_ptr<lab::AnalyserNode> an;
  JsAudioNode* w;

  if(node_as(ctx, this_val, an, &w))
    return JS_EXCEPTION;

  switch(magic) {
    case AN_PROP_FFTSIZE: {
      int32_t fftSize;
      if(js_analyser_fftsize(ctx, value, &fftSize))
        return JS_EXCEPTION;
      lab::ContextRenderLock renderLock(w->ctx.get(), "AnalyserNode.fftSize");
      an->setFftSize(renderLock, fftSize);
      break;
    }
    case AN_PROP_MINDECIBELS: {
      double d;
      if(qjsx::value(ctx, value, d))
        return JS_EXCEPTION;
      an->setMinDecibels(d);
      break;
    }
    case AN_PROP_MAXDECIBELS: {
      double d;
      if(qjsx::value(ctx, value, d))
        return JS_EXCEPTION;
      an->setMaxDecibels(d);
      break;
    }
    case AN_PROP_SMOOTHINGTIMECONSTANT: {
      double d;
      if(qjsx::value(ctx, value, d))
        return JS_EXCEPTION;
      an->setSmoothingTimeConstant(d);
      break;
    }
  }
  return JS_UNDEFINED;
}

enum {
  AN_METHOD_GET_FLOAT_FREQUENCY_DATA,
  AN_METHOD_GET_BYTE_FREQUENCY_DATA,
  AN_METHOD_GET_FLOAT_TIME_DOMAIN_DATA,
  AN_METHOD_GET_BYTE_TIME_DOMAIN_DATA,
};

// Fills the caller's T array(Float32Array or Uint8Array) with at most limit
// values produced by fill(vector<T>&); throws if the argument is another type.
template <class T, class F>
static JSValue
analyser_fill(JSContext* ctx, JSValueConst dest_val, size_t limit, F fill) {
  qjsx::array_view<T> dest;
  if(qjsx::get_array(ctx, dest_val, dest))
    return JS_EXCEPTION;

  std::vector<T> data(std::min(dest.size, limit));
  fill(data);
  std::copy(data.begin(), data.end(), dest.begin());
  return JS_UNDEFINED;
}

static JSValue
js_analyser_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  std::shared_ptr<lab::AnalyserNode> an;

  if(node_as(ctx, this_val, an))
    return JS_EXCEPTION;

  if(argc < 1)
    return JS_ThrowTypeError(ctx, "requires a typed array argument");

  // required size per spec: frequencyBinCount for frequency-domain data,
  // fftSize for time-domain data. Only fill as many values as the smaller
  // of that and what the caller's array can hold, per spec.
  switch(magic) {
    case AN_METHOD_GET_FLOAT_FREQUENCY_DATA:
      return analyser_fill<float>(ctx, argv[0], an->frequencyBinCount(), [&](std::vector<float>& d) {
        an->getFloatFrequencyData(d);
      });
    case AN_METHOD_GET_BYTE_FREQUENCY_DATA: {
      bool resample = false;
      if(argc > 1 && qjsx::value(ctx, argv[1], resample))
        return JS_EXCEPTION;
      return analyser_fill<uint8_t>(ctx, argv[0], an->frequencyBinCount(), [&](std::vector<uint8_t>& d) {
        an->getByteFrequencyData(d, resample);
      });
    }
    case AN_METHOD_GET_FLOAT_TIME_DOMAIN_DATA:
      return analyser_fill<float>(ctx, argv[0], an->fftSize(), [&](std::vector<float>& d) { an->getFloatTimeDomainData(d); });
    case AN_METHOD_GET_BYTE_TIME_DOMAIN_DATA:
      return analyser_fill<uint8_t>(ctx, argv[0], an->fftSize(), [&](std::vector<uint8_t>& d) { an->getByteTimeDomainData(d); });
  }
  return JS_UNDEFINED;
}

static JSClassDef js_analysernode_class = {
  .class_name = "AnalyserNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_analysernode_class_id>,
};

static const JSCFunctionListEntry js_analysernode_funcs[] = {
  JS_CGETSET_MAGIC_DEF("fftSize", js_analyser_get, js_analyser_set, AN_PROP_FFTSIZE),
  JS_CGETSET_MAGIC_DEF("frequencyBinCount", js_analyser_get, 0, AN_PROP_FREQUENCYBINCOUNT),
  JS_CGETSET_MAGIC_DEF("minDecibels", js_analyser_get, js_analyser_set, AN_PROP_MINDECIBELS),
  JS_CGETSET_MAGIC_DEF("maxDecibels", js_analyser_get, js_analyser_set, AN_PROP_MAXDECIBELS),
  JS_CGETSET_MAGIC_DEF("smoothingTimeConstant", js_analyser_get, js_analyser_set, AN_PROP_SMOOTHINGTIMECONSTANT),
  JS_CFUNC_MAGIC_DEF("getFloatFrequencyData", 1, js_analyser_method, AN_METHOD_GET_FLOAT_FREQUENCY_DATA),
  JS_CFUNC_MAGIC_DEF("getByteFrequencyData", 1, js_analyser_method, AN_METHOD_GET_BYTE_FREQUENCY_DATA),
  JS_CFUNC_MAGIC_DEF("getFloatTimeDomainData", 1, js_analyser_method, AN_METHOD_GET_FLOAT_TIME_DOMAIN_DATA),
  JS_CFUNC_MAGIC_DEF("getByteTimeDomainData", 1, js_analyser_method, AN_METHOD_GET_BYTE_TIME_DOMAIN_DATA),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AnalyserNode", JS_PROP_CONFIGURABLE),
};

/* ---------- DynamicsCompressorNode ---------- */

static JSValue
js_compressor_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "DynamicsCompressorNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;
  auto comp = std::make_shared<lab::DynamicsCompressorNode>(*ac);

  if(argc > 1 && JS_IsObject(argv[1])) {
    static const struct {
      const char* name;
      std::shared_ptr<lab::AudioParam> (lab::DynamicsCompressorNode::*getter)();
    } params[] = {
      { "threshold", &lab::DynamicsCompressorNode::threshold }, { "knee", &lab::DynamicsCompressorNode::knee },
      { "ratio", &lab::DynamicsCompressorNode::ratio },         { "attack", &lab::DynamicsCompressorNode::attack },
      { "release", &lab::DynamicsCompressorNode::release },
    };
    for(auto& p : params) {
      double d = 0;
      int r;
      if((r = qjsx::option(ctx, argv[1], p.name, d)) < 0)
        return JS_EXCEPTION;
      if(r > 0)
        (comp.get()->*p.getter)()->setValue(static_cast<float>(d));
    }
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_dynamicscompressornode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(comp), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

enum {
  DC_PROP_THRESHOLD,
  DC_PROP_KNEE,
  DC_PROP_RATIO,
  DC_PROP_ATTACK,
  DC_PROP_RELEASE,
  DC_PROP_REDUCTION,
};

static JSValue
js_compressor_get(JSContext* ctx, JSValueConst this_val, int magic) {
  std::shared_ptr<lab::DynamicsCompressorNode> comp;

  if(node_as(ctx, this_val, comp))
    return JS_EXCEPTION;

  switch(magic) {
    case DC_PROP_THRESHOLD: return make_audio_param_js(ctx, comp->threshold());
    case DC_PROP_KNEE: return make_audio_param_js(ctx, comp->knee());
    case DC_PROP_RATIO: return make_audio_param_js(ctx, comp->ratio());
    case DC_PROP_ATTACK: return make_audio_param_js(ctx, comp->attack());
    case DC_PROP_RELEASE: return make_audio_param_js(ctx, comp->release());
    case DC_PROP_REDUCTION: return JS_NewFloat64(ctx, comp->reduction()->value());
  }
  return JS_UNDEFINED;
}

static JSClassDef js_dynamicscompressornode_class = {
  .class_name = "DynamicsCompressorNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_dynamicscompressornode_class_id>,
};

static const JSCFunctionListEntry js_dynamicscompressornode_funcs[] = {
  JS_CGETSET_MAGIC_DEF("threshold", js_compressor_get, 0, DC_PROP_THRESHOLD),
  JS_CGETSET_MAGIC_DEF("knee", js_compressor_get, 0, DC_PROP_KNEE),
  JS_CGETSET_MAGIC_DEF("ratio", js_compressor_get, 0, DC_PROP_RATIO),
  JS_CGETSET_MAGIC_DEF("attack", js_compressor_get, 0, DC_PROP_ATTACK),
  JS_CGETSET_MAGIC_DEF("release", js_compressor_get, 0, DC_PROP_RELEASE),
  JS_CGETSET_MAGIC_DEF("reduction", js_compressor_get, 0, DC_PROP_REDUCTION),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "DynamicsCompressorNode", JS_PROP_CONFIGURABLE),
};

/* ---------- ConstantSourceNode ---------- */

static JSValue
js_constantsource_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "ConstantSourceNode requires an AudioContext");
  AudioContextPtr* acptr;
  if(!(acptr = qjsx::self<AudioContextPtr>(ctx, argv[0], js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac = *acptr;
  auto cs = std::make_shared<lab::ConstantSourceNode>(*ac);

  if(argc > 1 && JS_IsObject(argv[1])) {
    int r;
    double d = 0;
    if((r = qjsx::option(ctx, argv[1], "offset", d)) < 0)
      return JS_EXCEPTION;
    if(r > 0) {
      cs->offset()->setValue(static_cast<float>(d));
      cs->offset()->resetSmoothedValue();
    }
  }

  JSValue obj;
  if(JS_IsException(
         obj = qjsx::wrap<
             JsAudioNode>(ctx, new_target, js_constantsourcenode_class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(cs), ac })
     ))
    return obj;
  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

static JSValue
js_constantsource_get_offset(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::ConstantSourceNode> cs;

  if(node_as(ctx, this_val, cs))
    return JS_EXCEPTION;

  return make_audio_param_js(ctx, cs->offset());
}

static JSClassDef js_constantsourcenode_class = {
  .class_name = "ConstantSourceNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_constantsourcenode_class_id>,
};

static const JSCFunctionListEntry js_constantsourcenode_funcs[] = {
  JS_CGETSET_DEF("offset", js_constantsource_get_offset, NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "ConstantSourceNode", JS_PROP_CONFIGURABLE),
};

/* ---------- module init ---------- */

/* constructor of the abstract interfaces, for instanceof only */
static JSValue
js_illegal_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return JS_ThrowTypeError(ctx, "Illegal constructor");
}

int
js_labsound_init(JSContext* ctx, JSModuleDef* m) {
  audionode_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, audionode_proto, js_audionode_funcs, countof(js_audionode_funcs));
  audionode_ctor = JS_NewCFunction2(ctx, js_illegal_constructor, "AudioNode", 0, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, audionode_ctor, audionode_proto);

  audioscheduledsourcenode_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, audioscheduledsourcenode_proto, js_audioscheduledsourcenode_funcs, countof(js_audioscheduledsourcenode_funcs));
  JS_SetPrototype(ctx, audioscheduledsourcenode_proto, audionode_proto);
  /* AudioScheduledSourceNode: the base of the sources, for instanceof.
   *
   * ```js
   * osc instanceof AudioScheduledSourceNode; // true
   * osc.onended = function(e) {};            // {type: 'ended', target: osc}
   * osc.start(when);
   * osc.stop(when);
   * ```
   *
   *   playbackState         'unscheduled', 'scheduled', 'playing', ...
   *   hasFinished           boolean
   *   isPlayingOrScheduled  boolean
   *   startWhen             sample frame, -1 when never scheduled
   *
   *   throws   TypeError on `new AudioScheduledSourceNode()`
   *
   * members come from js_audioscheduledsourcenode_funcs */
  audioscheduledsourcenode_ctor =
      JS_NewCFunction2(ctx, js_illegal_constructor, "AudioScheduledSourceNode", 0, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, audioscheduledsourcenode_ctor, audioscheduledsourcenode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_audiocontext_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_audiocontext_class_id, &js_audiocontext_class);

  audiocontext_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, audiocontext_proto, js_baseaudiocontext_funcs, countof(js_baseaudiocontext_funcs));
  JS_SetPropertyFunctionList(ctx, audiocontext_proto, js_audiocontext_funcs, countof(js_audiocontext_funcs));
  JS_SetClassProto(ctx, js_audiocontext_class_id, audiocontext_proto);
  audiocontext_ctor = JS_NewCFunction2(ctx, js_audiocontext_constructor, "AudioContext", 0, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, audiocontext_ctor, audiocontext_proto);

  // OfflineAudioContext shares js_audiocontext_class_id/finalizer with
  // AudioContext(both just wrap a lab::AudioContext), but gets its own
  // prototype and constructor per spec -- see the comment above
  // js_audiocontext_constructor.
  offlineaudiocontext_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, offlineaudiocontext_proto, js_baseaudiocontext_funcs, countof(js_baseaudiocontext_funcs));
  JS_SetPropertyFunctionList(ctx, offlineaudiocontext_proto, js_offlineaudiocontext_funcs, countof(js_offlineaudiocontext_funcs));
  offlineaudiocontext_ctor = JS_NewCFunction2(ctx, js_offlineaudiocontext_constructor, "OfflineAudioContext", 3, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, offlineaudiocontext_ctor, offlineaudiocontext_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_audiodestinationnode_class_id);
  audio_nodes.add(js_audiodestinationnode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_audiodestinationnode_class_id, &js_audiodestinationnode_class);
  audiodestinationnode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, audiodestinationnode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, audiodestinationnode_proto, js_audiodestinationnode_funcs, countof(js_audiodestinationnode_funcs));
  JS_SetClassProto(ctx, js_audiodestinationnode_class_id, audiodestinationnode_proto);
  audiodestinationnode_ctor = JS_NewCFunction2(ctx, js_audiodestinationnode_constructor, "AudioDestinationNode", 0, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, audiodestinationnode_ctor, audiodestinationnode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_audiolistener_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_audiolistener_class_id, &js_audiolistener_class);
  audiolistener_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, audiolistener_proto, js_audiolistener_funcs, countof(js_audiolistener_funcs));
  JS_SetClassProto(ctx, js_audiolistener_class_id, audiolistener_proto);
  audiolistener_ctor = JS_NewCFunction2(ctx, js_audiolistener_constructor, "AudioListener", 0, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, audiolistener_ctor, audiolistener_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_audiodevice_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_audiodevice_class_id, &js_audiodevice_class);
  audiodevice_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, audiodevice_proto, js_audiodevice_funcs, countof(js_audiodevice_funcs));
  JS_SetClassProto(ctx, js_audiodevice_class_id, audiodevice_proto);
  audiodevice_ctor = JS_NewCFunction2(ctx, js_audiodevice_constructor, "AudioDevice", 0, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, audiodevice_ctor, audiodevice_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_oscillatornode_class_id);
  audio_nodes.add(js_oscillatornode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_oscillatornode_class_id, &js_oscillatornode_class);
  oscillatornode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, oscillatornode_proto, audioscheduledsourcenode_proto);
  JS_SetPropertyFunctionList(ctx, oscillatornode_proto, js_oscillatornode_funcs, countof(js_oscillatornode_funcs));
  JS_SetClassProto(ctx, js_oscillatornode_class_id, oscillatornode_proto);
  oscillatornode_ctor = JS_NewCFunction2(ctx, js_oscillator_constructor, "OscillatorNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, oscillatornode_ctor, oscillatornode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_gainnode_class_id);
  audio_nodes.add(js_gainnode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_gainnode_class_id, &js_gainnode_class);
  gainnode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, gainnode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, gainnode_proto, js_gainnode_funcs, countof(js_gainnode_funcs));
  JS_SetClassProto(ctx, js_gainnode_class_id, gainnode_proto);
  gainnode_ctor = JS_NewCFunction2(ctx, js_gain_constructor, "GainNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, gainnode_ctor, gainnode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_biquadfilternode_class_id);
  audio_nodes.add(js_biquadfilternode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_biquadfilternode_class_id, &js_biquadfilternode_class);
  biquadfilternode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, biquadfilternode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, biquadfilternode_proto, js_biquadfilternode_funcs, countof(js_biquadfilternode_funcs));
  JS_SetClassProto(ctx, js_biquadfilternode_class_id, biquadfilternode_proto);
  biquadfilternode_ctor = JS_NewCFunction2(ctx, js_biquadfilter_constructor, "BiquadFilterNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, biquadfilternode_ctor, biquadfilternode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_audiobuffer_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_audiobuffer_class_id, &js_audiobuffer_class);
  audiobuffer_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, audiobuffer_proto, js_audiobuffer_funcs, countof(js_audiobuffer_funcs));
  JS_SetClassProto(ctx, js_audiobuffer_class_id, audiobuffer_proto);
  audiobuffer_ctor = JS_NewCFunction2(ctx, js_audiobuffer_constructor, "AudioBuffer", 1, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, audiobuffer_ctor, audiobuffer_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_audiobuffersourcenode_class_id);
  audio_nodes.add(js_audiobuffersourcenode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_audiobuffersourcenode_class_id, &js_audiobuffersourcenode_class);
  audiobuffersourcenode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, audiobuffersourcenode_proto, audioscheduledsourcenode_proto);
  JS_SetPropertyFunctionList(ctx, audiobuffersourcenode_proto, js_audiobuffersourcenode_funcs, countof(js_audiobuffersourcenode_funcs));
  JS_SetClassProto(ctx, js_audiobuffersourcenode_class_id, audiobuffersourcenode_proto);
  audiobuffersourcenode_ctor = JS_NewCFunction2(ctx, js_absource_constructor, "AudioBufferSourceNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, audiobuffersourcenode_ctor, audiobuffersourcenode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_noisenode_class_id);
  audio_nodes.add(js_noisenode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_noisenode_class_id, &js_noisenode_class);
  noisenode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, noisenode_proto, audioscheduledsourcenode_proto);
  JS_SetPropertyFunctionList(ctx, noisenode_proto, js_noisenode_funcs, countof(js_noisenode_funcs));
  JS_SetClassProto(ctx, js_noisenode_class_id, noisenode_proto);
  noisenode_ctor = JS_NewCFunction2(ctx, js_noise_constructor, "NoiseNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, noisenode_ctor, noisenode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_iirfilternode_class_id);
  audio_nodes.add(js_iirfilternode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_iirfilternode_class_id, &js_iirfilternode_class);
  iirfilternode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, iirfilternode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, iirfilternode_proto, js_iirfilternode_funcs, countof(js_iirfilternode_funcs));
  JS_SetClassProto(ctx, js_iirfilternode_class_id, iirfilternode_proto);
  iirfilternode_ctor = JS_NewCFunction2(ctx, js_iirfilter_constructor, "IIRFilterNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, iirfilternode_ctor, iirfilternode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_delaynode_class_id);
  audio_nodes.add(js_delaynode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_delaynode_class_id, &js_delaynode_class);
  delaynode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, delaynode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, delaynode_proto, js_delaynode_funcs, countof(js_delaynode_funcs));
  JS_SetClassProto(ctx, js_delaynode_class_id, delaynode_proto);
  delaynode_ctor = JS_NewCFunction2(ctx, js_delay_constructor, "DelayNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, delaynode_ctor, delaynode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_waveshapernode_class_id);
  audio_nodes.add(js_waveshapernode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_waveshapernode_class_id, &js_waveshapernode_class);
  waveshapernode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, waveshapernode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, waveshapernode_proto, js_waveshapernode_funcs, countof(js_waveshapernode_funcs));
  JS_SetClassProto(ctx, js_waveshapernode_class_id, waveshapernode_proto);
  waveshapernode_ctor = JS_NewCFunction2(ctx, js_waveshaper_constructor, "WaveShaperNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, waveshapernode_ctor, waveshapernode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_stereopannernode_class_id);
  audio_nodes.add(js_stereopannernode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stereopannernode_class_id, &js_stereopannernode_class);
  stereopannernode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, stereopannernode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, stereopannernode_proto, js_stereopannernode_funcs, countof(js_stereopannernode_funcs));
  JS_SetClassProto(ctx, js_stereopannernode_class_id, stereopannernode_proto);
  stereopannernode_ctor = JS_NewCFunction2(ctx, js_stereopanner_constructor, "StereoPannerNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, stereopannernode_ctor, stereopannernode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_channelmergernode_class_id);
  audio_nodes.add(js_channelmergernode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_channelmergernode_class_id, &js_channelmergernode_class);
  channelmergernode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, channelmergernode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, channelmergernode_proto, js_channelmergernode_funcs, countof(js_channelmergernode_funcs));
  JS_SetClassProto(ctx, js_channelmergernode_class_id, channelmergernode_proto);
  channelmergernode_ctor = JS_NewCFunction2(ctx, js_channelmerger_constructor, "ChannelMergerNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, channelmergernode_ctor, channelmergernode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_channelsplitternode_class_id);
  audio_nodes.add(js_channelsplitternode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_channelsplitternode_class_id, &js_channelsplitternode_class);
  channelsplitternode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, channelsplitternode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, channelsplitternode_proto, js_channelsplitternode_funcs, countof(js_channelsplitternode_funcs));
  JS_SetClassProto(ctx, js_channelsplitternode_class_id, channelsplitternode_proto);
  channelsplitternode_ctor = JS_NewCFunction2(ctx, js_channelsplitter_constructor, "ChannelSplitterNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, channelsplitternode_ctor, channelsplitternode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_convolvernode_class_id);
  audio_nodes.add(js_convolvernode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_convolvernode_class_id, &js_convolvernode_class);
  convolvernode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, convolvernode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, convolvernode_proto, js_convolvernode_funcs, countof(js_convolvernode_funcs));
  JS_SetClassProto(ctx, js_convolvernode_class_id, convolvernode_proto);
  convolvernode_ctor = JS_NewCFunction2(ctx, js_convolver_constructor, "ConvolverNode", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, convolvernode_ctor, convolvernode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_analysernode_class_id);
  audio_nodes.add(js_analysernode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_analysernode_class_id, &js_analysernode_class);
  analysernode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, analysernode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, analysernode_proto, js_analysernode_funcs, countof(js_analysernode_funcs));
  JS_SetClassProto(ctx, js_analysernode_class_id, analysernode_proto);
  analysernode_ctor = JS_NewCFunction2(ctx, js_analyser_constructor, "AnalyserNode", 1, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, analysernode_ctor, analysernode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_dynamicscompressornode_class_id);
  audio_nodes.add(js_dynamicscompressornode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_dynamicscompressornode_class_id, &js_dynamicscompressornode_class);
  dynamicscompressornode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, dynamicscompressornode_proto, audionode_proto);
  JS_SetPropertyFunctionList(ctx, dynamicscompressornode_proto, js_dynamicscompressornode_funcs, countof(js_dynamicscompressornode_funcs));
  JS_SetClassProto(ctx, js_dynamicscompressornode_class_id, dynamicscompressornode_proto);
  dynamicscompressornode_ctor = JS_NewCFunction2(ctx, js_compressor_constructor, "DynamicsCompressorNode", 1, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, dynamicscompressornode_ctor, dynamicscompressornode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_constantsourcenode_class_id);
  audio_nodes.add(js_constantsourcenode_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_constantsourcenode_class_id, &js_constantsourcenode_class);
  constantsourcenode_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, constantsourcenode_proto, audioscheduledsourcenode_proto);
  JS_SetPropertyFunctionList(ctx, constantsourcenode_proto, js_constantsourcenode_funcs, countof(js_constantsourcenode_funcs));
  JS_SetClassProto(ctx, js_constantsourcenode_class_id, constantsourcenode_proto);
  constantsourcenode_ctor = JS_NewCFunction2(ctx, js_constantsource_constructor, "ConstantSourceNode", 1, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, constantsourcenode_ctor, constantsourcenode_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_audiosetting_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_audiosetting_class_id, &js_audiosetting_class);
  audiosetting_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, audiosetting_proto, js_audiosetting_funcs, countof(js_audiosetting_funcs));
  JS_SetClassProto(ctx, js_audiosetting_class_id, audiosetting_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_audioparam_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_audioparam_class_id, &js_audioparam_class);
  audioparam_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, audioparam_proto, js_audioparam_funcs, countof(js_audioparam_funcs));
  JS_SetClassProto(ctx, js_audioparam_class_id, audioparam_proto);

  // audionode_proto/audioscheduledsourcenode_proto aren't a real node's
  // class proto(no JS_SetClassProto to hand off their JS_NewObject ref),
  // just shared link objects in the prototype chain -drop our extra ref
  // now that every node proto above holds its own via JS_SetPrototype.
  JS_FreeValue(ctx, audioscheduledsourcenode_proto);
  JS_FreeValue(ctx, audionode_proto);

  if(m) {
    JS_SetModuleExport(ctx, m, "AudioNode", audionode_ctor);
    JS_SetModuleExport(ctx, m, "AudioScheduledSourceNode", audioscheduledsourcenode_ctor);
    JS_SetModuleExport(ctx, m, "AudioContext", audiocontext_ctor);
    JS_SetModuleExport(ctx, m, "OfflineAudioContext", offlineaudiocontext_ctor);
    JS_SetModuleExport(ctx, m, "AudioDestinationNode", audiodestinationnode_ctor);
    JS_SetModuleExport(ctx, m, "AudioListener", audiolistener_ctor);
    JS_SetModuleExport(ctx, m, "AudioDevice", audiodevice_ctor);
    JS_SetModuleExport(ctx, m, "OscillatorNode", oscillatornode_ctor);
    JS_SetModuleExport(ctx, m, "GainNode", gainnode_ctor);
    JS_SetModuleExport(ctx, m, "BiquadFilterNode", biquadfilternode_ctor);
    JS_SetModuleExport(ctx, m, "IIRFilterNode", iirfilternode_ctor);
    JS_SetModuleExport(ctx, m, "AudioBufferSourceNode", audiobuffersourcenode_ctor);
    JS_SetModuleExport(ctx, m, "NoiseNode", noisenode_ctor);
    JS_SetModuleExport(ctx, m, "DelayNode", delaynode_ctor);
    JS_SetModuleExport(ctx, m, "WaveShaperNode", waveshapernode_ctor);
    JS_SetModuleExport(ctx, m, "StereoPannerNode", stereopannernode_ctor);
    JS_SetModuleExport(ctx, m, "ChannelMergerNode", channelmergernode_ctor);
    JS_SetModuleExport(ctx, m, "ChannelSplitterNode", channelsplitternode_ctor);
    JS_SetModuleExport(ctx, m, "AudioBuffer", audiobuffer_ctor);
    JS_SetModuleExport(ctx, m, "ConvolverNode", convolvernode_ctor);
    JS_SetModuleExport(ctx, m, "AnalyserNode", analysernode_ctor);
    JS_SetModuleExport(ctx, m, "DynamicsCompressorNode", dynamicscompressornode_ctor);
    JS_SetModuleExport(ctx, m, "ConstantSourceNode", constantsourcenode_ctor);
  }

  return 0;
}

extern "C" VISIBLE void
js_labsound_add_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "AudioNode");
  JS_AddModuleExport(ctx, m, "AudioScheduledSourceNode");
  JS_AddModuleExport(ctx, m, "AudioContext");
  JS_AddModuleExport(ctx, m, "OfflineAudioContext");
  JS_AddModuleExport(ctx, m, "AudioDestinationNode");
  JS_AddModuleExport(ctx, m, "AudioListener");
  JS_AddModuleExport(ctx, m, "AudioDevice");
  JS_AddModuleExport(ctx, m, "OscillatorNode");
  JS_AddModuleExport(ctx, m, "GainNode");
  JS_AddModuleExport(ctx, m, "BiquadFilterNode");
  JS_AddModuleExport(ctx, m, "IIRFilterNode");
  JS_AddModuleExport(ctx, m, "AudioBufferSourceNode");
  JS_AddModuleExport(ctx, m, "NoiseNode");
  JS_AddModuleExport(ctx, m, "DelayNode");
  JS_AddModuleExport(ctx, m, "WaveShaperNode");
  JS_AddModuleExport(ctx, m, "StereoPannerNode");
  JS_AddModuleExport(ctx, m, "ChannelMergerNode");
  JS_AddModuleExport(ctx, m, "ChannelSplitterNode");
  JS_AddModuleExport(ctx, m, "AudioBuffer");
  JS_AddModuleExport(ctx, m, "ConvolverNode");
  JS_AddModuleExport(ctx, m, "AnalyserNode");
  JS_AddModuleExport(ctx, m, "DynamicsCompressorNode");
  JS_AddModuleExport(ctx, m, "ConstantSourceNode");
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_labsound
#endif

extern "C" VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_labsound_init))) {
    char *lf, *ll;

    if((lf = getenv("LABSOUND_LOGFILE"))) {
      FILE* f;

      if((f = fopen(lf, "a")))
        log_set_fp(f);
    }

    if((ll = getenv("LABSOUND_LOGLEVEL"))) {
      log_set_level(atoi(ll));
    }

    if(!lf && !ll)
      log_set_quiet(1);

    js_labsound_add_exports(ctx, m);
  }

  return m;
}
