// labsound-sampled-source-stays-playing-after-end: a buffer source that played
// to its end is no longer PLAYING, and it can be started again.
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/AudioNodeOutput.h"
#include "LabSound/core/SampledAudioNode.h"
#include "LabSound/extended/AudioContextLock.h"

#include <cmath>
#include <iostream>
#include <memory>

using namespace lab;

// the loudest sample over the next quanta
static float
render(std::shared_ptr<AudioDestinationNode>& dest, std::shared_ptr<AudioBus>& scratch, int quanta) {
  float peak = 0;
  for(int q = 0; q < quanta; ++q) {
    dest->offlineRender(scratch.get(), AudioNode::ProcessingSizeInFrames);
    for(int i = 0; i < scratch->length(); ++i)
      peak = std::max(peak, std::fabs(scratch->channel(0)->data()[i]));
  }
  return peak;
}

int
main() {
  auto ac = std::make_shared<AudioContext>(true, true);
  AudioStreamConfig inCfg, outCfg;
  outCfg.device_index = -1;
  outCfg.desired_channels = 1;
  outCfg.desired_samplerate = 44100;
  auto device = std::make_shared<AudioDevice_Null>(inCfg, outCfg);
  auto dest = std::make_shared<AudioDestinationNode>(*ac, device);
  device->setDestinationNode(dest);
  ac->setDestinationNode(dest);

  auto buffer = std::make_shared<AudioBus>(1, 512, true);
  buffer->setSampleRate(44100);
  for(int i = 0; i < 512; ++i)
    buffer->channel(0)->mutableData()[i] = 0.5f;

  auto src = std::make_shared<SampledAudioNode>(*ac);
  {
    ContextRenderLock r(ac.get(), "test");
    src->setBus(r, buffer);
  }
  ac->connect(dest, src, 0, 0);
  auto scratch = std::make_shared<AudioBus>(1, AudioNode::ProcessingSizeInFrames, true);
  int failed = 0;

  for(int round = 1; round <= 2; ++round) {
    src->schedule(0.0);
    float peak = render(dest, scratch, 16);
    auto st = src->schedulingState();

    if(peak < 0.1f) {
      std::cout << "FAIL: round " << round << " is silent\n";
      failed++;
    }
    if(st != SchedulingState::UNSCHEDULED && st != SchedulingState::FINISHED) {
      std::cout << "FAIL: round " << round << " ended in " << schedulingStateName(st) << "\n";
      failed++;
    }
  }

  if(!failed)
    std::cout << "PASS: a played out source ends and restarts\n";
  return failed ? 1 : 0;
}
