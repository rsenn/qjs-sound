// RtWvIn for the browser: the real RtWvIn.h (so sizeof and members match what quickjs-stk.cpp was compiled
// against), different method bodies.
//
// Native: RtAudio's input callback fills a C++ ring that tick() drains. Here: the page's AudioWorklet
// (web/rtin-worklet.js) captures the microphone into a SharedArrayBuffer ring, tick() reads it block by block and
// waits while it is empty (wasm/shims/qjs-audio-lib.js). Needs a Worker; the page supplies the ring.
#include "RtWvIn.h"
#include <vector>

extern "C" {
int qjs_audio_in_open(int rate);
int qjs_audio_in_read(float* samples, int frames, int channels);
void qjs_audio_in_flush(void);
}

namespace stk {

RtWvIn::RtWvIn(unsigned int nChannels, StkFloat sampleRate, int deviceIndex, int bufferFrames, int nBuffers)
    : stopped_(true), readIndex_(0), writeIndex_(0), framesFilled_(0) {
  switch(qjs_audio_in_open((int)Stk::sampleRate())) {
    case -1: handleError("RtWvIn: no audio input (pick Microphone on the web/ page, which provides the ring)", StkError::AUDIO_SYSTEM);
    case -3: handleError("RtWvIn: Stk::sampleRate() differs from the AudioContext sample rate", StkError::AUDIO_SYSTEM);
  }

  // one block of bufferFrames, refilled when readIndex_ reaches the end; framesFilled_ is its length
  data_.resize(bufferFrames, nChannels);
  lastFrame_.resize(1, nChannels, 0.0);
  readIndex_ = bufferFrames; // empty: the first tick() fills it
  writeIndex_ = bufferFrames;
}

RtWvIn::~RtWvIn() {}

void RtWvIn::start() {
  if(stopped_) {
    qjs_audio_in_flush();
    readIndex_ = writeIndex_; // nothing buffered survives a restart
    stopped_ = false;
  }
}

void RtWvIn::stop() { stopped_ = true; }

StkFloat RtWvIn::tick(unsigned int channel) {
  if(stopped_)
    start();

  unsigned int nChannels = lastFrame_.channels();

  if(readIndex_ >= writeIndex_) {
    std::vector<float> block(data_.size()); // the ring is Float32, StkFloat is double

    if(qjs_audio_in_read(block.data(), (int)data_.frames(), (int)nChannels) < 0) {
      stopped_ = true;
      return 0.0;
    }

    for(size_t i = 0; i < block.size(); i++)
      data_[i] = block[i];

    readIndex_ = 0;
    writeIndex_ = data_.frames();
  }

  for(unsigned int i = 0; i < nChannels; i++)
    lastFrame_[i] = data_[readIndex_ * nChannels + i];

  readIndex_++;
  return lastFrame_[channel];
}

StkFrames& RtWvIn::tick(StkFrames& frames, unsigned int channel) {
  StkFloat* samples = &frames[channel];
  unsigned int j, hop = frames.channels() - data_.channels();

  for(unsigned int i = 0; i < frames.frames(); i++, samples += hop) {
    this->tick();
    for(j = 0; j < lastFrame_.channels(); j++)
      *samples++ = lastFrame_[j];
  }

  return frames;
}

void RtWvIn::fillBuffer(void*, unsigned int) {}

} // namespace stk
