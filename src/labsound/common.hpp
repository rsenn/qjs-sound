/* what the files of the labsound binding share */
#ifndef LABSOUND_COMMON_HPP
#define LABSOUND_COMMON_HPP

#include <quickjs-compat.h>
#ifndef QUICKJS_NG
#include <cutils.h>
#endif
#include "../../defines.h"
#include "../../js-utils.hpp"
#include "../../js-iterator.hpp"
#include "LabSound/LabSound.h"
#ifndef SOUND_NO_REALTIME
#include "LabSound/backends/AudioDevice_RtAudio.h"
#endif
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

namespace lsjs {

using namespace qjsx;

typedef void class_members_fn(qjsx::class_init&);

template <auto& List>
void
class_members(qjsx::class_init& c) {
  c.funcs(List);
}

extern JSClassID js_audiocontext_class_id;
extern JSClassID js_audiodestinationnode_class_id;
extern JSClassID js_audiolistener_class_id;
extern JSClassID js_audiodevice_class_id;
extern JSClassID js_oscillatornode_class_id;
extern JSClassID js_gainnode_class_id;
extern JSClassID js_biquadfilternode_class_id;
extern JSClassID js_iirfilternode_class_id;
extern JSClassID js_audiobuffersourcenode_class_id;
extern JSClassID js_noisenode_class_id;
extern JSClassID js_delaynode_class_id;
extern JSClassID js_waveshapernode_class_id;
extern JSClassID js_stereopannernode_class_id;
extern JSClassID js_channelsplitternode_class_id;
extern JSClassID js_channelmergernode_class_id;
extern JSClassID js_convolvernode_class_id;
extern JSClassID js_analysernode_class_id;
extern JSClassID js_dynamicscompressornode_class_id;
extern JSClassID js_constantsourcenode_class_id;
extern JSClassID js_audiobuffer_class_id;
extern JSClassID js_audiosetting_class_id;
extern JSClassID js_audioparam_class_id;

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

/* Browser-style factories: browser code calls ctx.createGain() where the
 * bindings only expose constructors; CN_* also index labsound_ctors. */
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
  CN_IIRFILTER,
  CN_AUDIOBUFFER,
  CN_COUNT,
};

/* m_channelCount without the engine's assert; see SchedulerAccess */
struct NodeAccess : lab::AudioNode {
  static int
  channel_count(lab::AudioNode& n) {
    return (n.*(&NodeAccess::_self))->m_channelCount;
  }
};

enum {
  CL_RESUME,
  CL_SUSPEND,
  CL_CLOSE,
};

/* start/stop times are absolute context time in the engine. _self is protected, so the scheduler is reached through
   a pointer-to-member named via a derived class. */
struct SchedulerAccess : lab::AudioScheduledSourceNode {
  static double
  stop_seconds(lab::AudioScheduledSourceNode& n) {
    auto& sched = (n.*(&SchedulerAccess::_self))->_scheduler;
    return static_cast<double>(sched._stopWhen) / sched._sampleRate;
  }
};

extern class_members_fn* const js_baseaudiocontext_members;
extern class_members_fn* const js_audiocontext_members;
extern class_members_fn* const js_offlineaudiocontext_members;
extern class_members_fn* const js_audionode_members;
extern class_members_fn* const js_audioscheduledsourcenode_members;
extern class_members_fn* const js_audiodestinationnode_members;
extern class_members_fn* const js_audiolistener_members;
extern class_members_fn* const js_audiodevice_members;
extern class_members_fn* const js_oscillatornode_members;
extern class_members_fn* const js_noisenode_members;
extern class_members_fn* const js_constantsourcenode_members;
extern class_members_fn* const js_audioparam_members;
extern class_members_fn* const js_audiosetting_members;
extern class_members_fn* const js_audiobuffer_members;
extern class_members_fn* const js_audiobuffersourcenode_members;
extern class_members_fn* const js_gainnode_members;
extern class_members_fn* const js_biquadfilternode_members;
extern class_members_fn* const js_delaynode_members;
extern class_members_fn* const js_iirfilternode_members;
extern class_members_fn* const js_waveshapernode_members;
extern class_members_fn* const js_convolvernode_members;
extern class_members_fn* const js_dynamicscompressornode_members;
extern class_members_fn* const js_stereopannernode_members;
extern class_members_fn* const js_channelmergernode_members;
extern class_members_fn* const js_channelsplitternode_members;
extern class_members_fn* const js_analysernode_members;

extern qjsx::class_group<JsAudioNode> audio_nodes;
JsAudioNode* any_audio_node(JSValueConst v);
JsAudioParam* any_audio_param(JSValueConst v);
JSValue make_audio_setting_js(JSContext* ctx, std::shared_ptr<lab::AudioSetting> s);
int read_float_array(JSContext* ctx, JSValueConst val, std::vector<float>& out);
JSValue make_audio_buffer_js(JSContext* ctx, std::shared_ptr<lab::AudioBus> bus);
JSValue make_audio_node_js(JSContext* ctx, JSClassID class_id, std::shared_ptr<lab::AudioNode> node, AudioContextPtr ac);
JSValue make_audio_param_js(JSContext* ctx, std::shared_ptr<lab::AudioParam> param);
void anchor_node_in_context(JSContext* ctx, JSValueConst ac_jsval, JSValueConst node_jsval);
std::pair<lab::AudioStreamConfig, lab::AudioStreamConfig> get_default_device_config();
JSValue js_audiocontext_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
JSValue js_offlineaudiocontext_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
int get_index(JSContext* ctx, int argc, JSValueConst argv[], int i, int count, const char* what, int32_t& out);
extern JSClassDef js_audiocontext_class;
extern JSContextStore labsound_ctors;
JSValue js_audiocontext_create_node(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic);
JSValue js_audiocontext_create_iirfilter(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]);
JSValue js_audiocontext_create_buffer(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]);
bool offline_is_done(JSContext* ctx, JSValueConst this_val);
JSValue js_audiocontext_lifecycle(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic);
JSValue js_audiocontext_start_rendering(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]);
void ended_dispatch(lab::AudioContext& ac, bool done);
int ended_arm(JSContext* ctx, JSValueConst node_obj, bool starting);
int ended_started(JSContext* ctx, JSValueConst node_obj);
float engine_when(lab::AudioScheduledSourceNode&, double when);
JSValue js_audiodestinationnode_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_audiodestinationnode_class;
JSValue js_audiolistener_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_audiolistener_class;
JSValue js_audiodevice_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_audiodevice_class;
JSValue js_oscillator_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_oscillatornode_class;
JSValue js_noise_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_noisenode_class;
JSValue js_constantsource_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_constantsourcenode_class;
extern JSClassDef js_audioparam_class;
extern JSClassDef js_audiosetting_class;
JSValue js_audiobuffer_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_audiobuffer_class;
JSValue js_absource_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_audiobuffersourcenode_class;
JSValue js_gain_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_gainnode_class;
JSValue js_biquadfilter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_biquadfilternode_class;
JSValue js_delay_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_delaynode_class;
JSValue js_iirfilter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_iirfilternode_class;
JSValue js_waveshaper_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_waveshapernode_class;
JSValue js_convolver_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_convolvernode_class;
JSValue js_compressor_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_dynamicscompressornode_class;
JSValue js_stereopanner_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_stereopannernode_class;
JSValue js_channelmerger_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_channelmergernode_class;
JSValue js_channelsplitter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_channelsplitternode_class;
JSValue js_analyser_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]);
extern JSClassDef js_analysernode_class;

} // namespace lsjs

#include "accessors.hpp"

#endif /* LABSOUND_COMMON_HPP */
