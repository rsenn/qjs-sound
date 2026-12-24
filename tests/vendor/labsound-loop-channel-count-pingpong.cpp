// labsound-loop-channel-count-pingpong: a feedback loop settles on one channel
// when the source feeding it goes from 2 channels to 1, and keeps its signal.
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

static int
run(int stereoQuanta) {
  auto ac = std::make_shared<AudioContext>(true, true);
  AudioStreamConfig inCfg, outCfg;
  outCfg.device_index = -1;
  outCfg.desired_channels = 2;
  outCfg.desired_samplerate = 44100;
  auto device = std::make_shared<AudioDevice_Null>(inCfg, outCfg);
  auto dest = std::make_shared<AudioDestinationNode>(*ac, device);
  device->setDestinationNode(dest);
  ac->setDestinationNode(dest);

  auto source = [&](int channels) {
    auto buffer = std::make_shared<AudioBus>(channels, 4096, true);
    buffer->setSampleRate(44100);
    for(int c = 0; c < channels; ++c)
      for(int i = 0; i < 4096; ++i)
        buffer->channel(c)->mutableData()[i] = 0.5f;
    auto src = std::make_shared<SampledAudioNode>(*ac);
    ContextRenderLock r(ac.get(), "test");
    src->setBus(r, buffer);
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

  render(stereoQuanta);
  int failed = 0;
  ac->disconnect(delay, stereo, 0, 0);
  ac->connect(delay, mono, 0, 0);
  render(200);

  // no quantum may be silenced and the two nodes must agree; 0.5 from the
  // source plus the loop's feedback at gain 0.5 settles at 1
  for(int q = 0; q < 8; ++q) {
    render(1);
    int d = channels(delay), g = channels(gain);
    float v = scratch->channel(0)->data()[0];
    if(d != g || std::fabs(v - 1.f) > 0.05f) {
      std::cout << "FAIL: " << stereoQuanta << " stereo quanta, quantum " << q << ": delay " << d << " ch, gain " << g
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
    failed += run(n);

  if(!failed)
    std::cout << "PASS: the loop keeps its signal when the source goes from 2 channels to 1\n";
  return failed ? 1 : 0;
}
