// labsound-loop-channel-count-pingpong: the delay and gain of a feedback loop
// agree on a channel count, and the loop keeps its signal, when the source
// feeding it goes from 2 channels to 1.
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/AudioNodeOutput.h"
#include "LabSound/core/AudioSetting.h"
#include "LabSound/core/DelayNode.h"
#include "LabSound/core/GainNode.h"
#include "LabSound/core/SampledAudioNode.h"
#include "LabSound/extended/AudioContextLock.h"

#include <cmath>
#include <iostream>
#include <memory>

using namespace lab;

// swapBus: the one source changes to a mono buffer while playing, else a
// mono source replaces the stereo one; gainOut: the destination pulls the gain,
// not the delay, which reverses the pull order in the loop
static int
run(int stereoQuanta, bool swapBus, bool gainOut) {
  auto ac = std::make_shared<AudioContext>(true, true);
  AudioStreamConfig inCfg, outCfg;
  outCfg.device_index = -1;
  outCfg.desired_channels = 2;
  outCfg.desired_samplerate = 44100;
  auto device = std::make_shared<AudioDevice_Null>(inCfg, outCfg);
  auto dest = std::make_shared<AudioDestinationNode>(*ac, device);
  device->setDestinationNode(dest);
  ac->setDestinationNode(dest);

  auto bus = [&](int channels) {
    auto buffer = std::make_shared<AudioBus>(channels, 4096, true);
    buffer->setSampleRate(44100);
    for(int c = 0; c < channels; ++c)
      for(int i = 0; i < 4096; ++i)
        buffer->channel(c)->mutableData()[i] = 0.5f;
    return buffer;
  };
  auto source = [&](int channels) {
    auto src = std::make_shared<SampledAudioNode>(*ac);
    ContextRenderLock r(ac.get(), "test");
    src->setBus(r, bus(channels));
    src->schedule(0.0, -1);
    return src;
  };

  auto delay = std::make_shared<DelayNode>(*ac, 1.0);
  auto gain = std::make_shared<GainNode>(*ac);
  delay->delayTime()->setFloat(0.01f);
  gain->gain()->setValue(0.5f);
  auto stereo = source(2), mono = source(1);

  ac->connect(delay, stereo, 0, 0);
  ac->connect(gain, delay, 0, 0);
  ac->connect(delay, gain, 0, 0);
  if(gainOut)
    ac->connect(dest, gain, 0, 0);
  else
    ac->connect(dest, delay, 0, 0);

  auto scratch = std::make_shared<AudioBus>(2, AudioNode::ProcessingSizeInFrames, true);
  auto render = [&](int quanta) {
    for(int q = 0; q < quanta; ++q)
      dest->offlineRender(scratch.get(), AudioNode::ProcessingSizeInFrames);
  };
  auto channels = [&](std::shared_ptr<AudioNode> n) {
    ContextRenderLock r(ac.get(), "test");
    return (int)n->output(0)->bus(r)->numberOfChannels();
  };

  int failed = 0, most = 0;

  for(int q = 0; q < stereoQuanta; ++q) {
    render(1);
    most = std::max(most, channels(stereo));
  }

  if(swapBus)
    stereo->setBus(bus(1));
  else {
    ac->disconnect(delay, stereo, 0, 0);
    ac->connect(delay, mono, 0, 0);
  }

  for(int q = 0; q < 200; ++q) {
    render(1);
    most = std::max(most, channels(delay));
  }

  if(most != 2) {
    std::cout << "FAIL: " << stereoQuanta << " stereo quanta: at most " << most << " channels seen\n";
    failed++;
  }

  // no quantum may be silenced and the two nodes must agree; 0.5 from the
  // source plus the loop's feedback at gain 0.5 settles at 1
  for(int q = 0; q < 8; ++q) {
    render(1);
    int d = channels(delay), g = channels(gain);
    float v = scratch->channel(0)->data()[0];
    if(d != g || std::fabs(v - (gainOut ? 0.5f : 1.f)) > 0.05f) {
      std::cout << "FAIL: " << (gainOut ? "gain out, " : "") << (swapBus ? "bus, " : "source, ") << stereoQuanta << " stereo quanta, quantum " << q << ": delay " << d << " ch, gain " << g
                << " ch, out " << v << "\n";
      failed++;
    }
  }
  return failed;
}

int
main() {
  int failed = 0;

  for(int n : {1, 2, 3, 100, 101})
    for(bool swapBus : {false, true})
      for(bool gainOut : {false, true})
        failed += run(n, swapBus, gainOut);

  if(!failed)
    std::cout << "PASS: the loop keeps its signal when the source goes from 2 channels to 1\n";
  return failed ? 1 : 0;
}
