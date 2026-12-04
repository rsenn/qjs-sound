// labsound-scheduler-first-quantum-skipped: nodes render at context frame 0
// BUGS canonical name: labsound-scheduler-first-quantum-skipped
// Repro: a constant 1 source started at 0 must be audible in the first
// render quantum; AudioNodeScheduler::update() returned early at frame 0
// (_epoch starts at 0), so every node skipped the first 128 frames.
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/ConstantSourceNode.h"

#include <cmath>
#include <iostream>
#include <memory>

int main() {
    using namespace lab;
    auto ac = std::make_shared<AudioContext>(true, true);
    AudioStreamConfig inCfg, outCfg;
    outCfg.device_index = -1;
    outCfg.desired_channels = 1;
    outCfg.desired_samplerate = 22050;
    auto device = std::make_shared<AudioDevice_Null>(inCfg, outCfg);
    auto dest = std::make_shared<AudioDestinationNode>(*ac, device);
    device->setDestinationNode(dest);
    ac->setDestinationNode(dest);

    auto src = std::make_shared<ConstantSourceNode>(*ac.get());
    ac->connect(dest, src, 0, 0);
    src->start(0.f);

    const int quantum = AudioNode::ProcessingSizeInFrames;
    auto scratch = std::make_shared<AudioBus>(1, quantum, true);
    dest->offlineRender(scratch.get(), quantum);
    float last = scratch->channel(0)->data()[quantum - 1];
    bool ok = std::abs(last - 1.f) < 1e-3f;
    std::cout << (ok ? "PASS" : "FAIL") << ": last sample of the first quantum=" << last << " want 1\n";
    return ok ? 0 : 1;
}
