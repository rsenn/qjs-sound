// RtWvOut for the browser: same class (the real RtWvOut.h, so sizeof and members match what
// quickjs-stk.cpp was compiled against), different method bodies.
//
// Native: tick() fills a C++ ring that RtAudio's callback drains. Here: tick() pushes frames into a
// SharedArrayBuffer ring that an AudioWorklet drains (wasm/shims/qjs-audio-lib.js), blocking while it
// is full, like the native tick() does. Needs a Worker; the page supplies the ring.
#include "RtWvOut.h"
#include <vector>

extern "C" {
int qjs_audio_open(int channels, int rate);
int qjs_audio_push(const float* samples, int frames);
}

namespace stk {

RtWvOut::RtWvOut(unsigned int nChannels, StkFloat sampleRate, int deviceIndex, int bufferFrames, int nBuffers)
    : stopped_(true), readIndex_(0), writeIndex_(0), framesFilled_(0), status_(0) {
  // the native constructor also ignores its sampleRate argument: the stream runs at Stk::sampleRate()
  switch(qjs_audio_open(nChannels, (int)Stk::sampleRate())) {
    case -1: handleError("RtWvOut: no audio output (run it in the web/ worker, which provides the ring)", StkError::AUDIO_SYSTEM);
    case -2: handleError("RtWvOut: the channel count differs from the audio ring", StkError::AUDIO_SYSTEM);
    case -3: handleError("RtWvOut: Stk::sampleRate() differs from the AudioContext sample rate", StkError::AUDIO_SYSTEM);
  }

  data_.resize(1, nChannels); // the channel count of the stream; there is no sample buffer here
}

RtWvOut::~RtWvOut(void) {}

void RtWvOut::start(void) { stopped_ = false; }

void RtWvOut::stop(void) { stopped_ = true; }

void RtWvOut::tick(const StkFloat sample) {
  unsigned int nChannels = data_.channels();
  StkFloat input = sample;
  std::vector<float> frame(nChannels);

  clipTest(input);
  for(unsigned int i = 0; i < nChannels; i++)
    frame[i] = (float)input;

  stopped_ = false;
  qjs_audio_push(frame.data(), 1);
  frameCounter_++;
}

void RtWvOut::tick(const StkFrames& frames) {
  unsigned int nChannels = data_.channels(), n = frames.frames();

  if(frames.channels() != nChannels) {
    oStream_ << "RtWvOut::tick(): incompatible channel value in StkFrames argument!";
    handleError(StkError::FUNCTION_ARGUMENT);
  }

  std::vector<float> samples((size_t)n * nChannels);

  for(size_t i = 0; i < samples.size(); i++) {
    StkFloat v = frames[i];

    clipTest(v);
    samples[i] = (float)v;
  }

  stopped_ = false;
  qjs_audio_push(samples.data(), n);
  frameCounter_ += n;
}

// not used here: RtAudio has no stream to call it
int RtWvOut::readBuffer(void*, unsigned int) { return 0; }

} // namespace stk
