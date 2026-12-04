// labsound-scheduler-declick-envelope: sources start at full level
// BUGS canonical name: labsound-scheduler-declick-envelope
// Repro: a constant 1 source started at 0 must output 1 from the first
// sample, as in Web Audio; a 64-sample linear fade-in on every node of the
// graph made sample 0 equal 0 and sample 32 equal 0.25.
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/ConstantSourceNode.h"
#include "LabSound/core/GainNode.h"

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
    auto gain = std::make_shared<GainNode>(*ac.get());
    gain->gain()->setValueAtTime(0.5f, 0.f);
    ac->connect(gain, src, 0, 0);
    ac->connect(dest, gain, 0, 0);
    src->start(0.f);

    const int quantum = AudioNode::ProcessingSizeInFrames;
    auto scratch = std::make_shared<AudioBus>(1, quantum, true);
    dest->offlineRender(scratch.get(), quantum);
    int rc = 0;
    for(int i : {0, 1, 32, 63, 127}) {
        float v = scratch->channel(0)->data()[i];
        bool ok = std::abs(v - 0.5f) < 1e-3f;
        std::cout << (ok ? "PASS" : "FAIL") << ": sample " << i << "=" << v << " want 0.5\n";
        if(!ok) rc = 1;
    }
    return rc;
}
