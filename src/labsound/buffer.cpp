/* AudioBuffer */
#include "common.hpp"

namespace lsjs {

JSClassID js_audiobuffer_class_id;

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

JSValue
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

JSClassDef js_audiobuffer_class = {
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

class_members_fn* const js_audiobuffer_members = class_members<js_audiobuffer_funcs>;

} // namespace lsjs
