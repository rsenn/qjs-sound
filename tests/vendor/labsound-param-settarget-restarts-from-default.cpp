// labsound-param-settarget-restarts-from-default: setTargetAtTime start value
// BUGS canonical name: labsound-param-settarget-restarts-from-default
// Repro: gain.setValueAtTime(0.5, 0); gain.setTargetAtTime(0, 0, 0.025) on a
// gain fed by a constant 1 must decay from 0.5: out(t) = 0.5*exp(-t/0.025).
// The first render quantum of a gain is skipped, so the timeline is first
// read at t > 0 and used to start the decay from the default value 1.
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
    const float sr = 22050.f;
    auto ac = std::make_shared<AudioContext>(true, true);
    AudioStreamConfig inCfg, outCfg;
    outCfg.device_index = -1;
    outCfg.desired_channels = 1;
    outCfg.desired_samplerate = sr;
    auto device = std::make_shared<AudioDevice_Null>(inCfg, outCfg);
    auto dest = std::make_shared<AudioDestinationNode>(*ac, device);
    device->setDestinationNode(dest);
    ac->setDestinationNode(dest);

    auto src = std::make_shared<ConstantSourceNode>(*ac.get());
    src->offset()->setValue(1.f);
    auto gain = std::make_shared<GainNode>(*ac.get());
    gain->gain()->setValueAtTime(0.5f, 0.f);
    gain->gain()->setTargetAtTime(0.f, 0.f, 0.025f);
    ac->connect(gain, src, 0, 0);
    ac->connect(dest, gain, 0, 0);
    src->start(0.f);

    const int quantum = AudioNode::ProcessingSizeInFrames;
    auto scratch = std::make_shared<AudioBus>(1, quantum, true);
    float peak = 0.f;
    int rc = 0;
    for(int q = 0; q < 24; ++q) {
        dest->offlineRender(scratch.get(), quantum);
        for(int i = 0; i < quantum; ++i)
            peak = std::max(peak, std::abs(scratch->channel(0)->data()[i]));
        if(q >= 4) {
            double t = ((q + 1) * quantum - 1) / sr;
            float want = 0.5f * std::exp(-t / 0.025);
            float got = scratch->channel(0)->data()[quantum - 1];
            if(std::abs(got - want) > 0.01f * 0.5f) {
                std::cout << "FAIL: q=" << q << " got=" << got << " want=" << want << "\n";
                rc = 1;
            }
        }
    }
    if(peak > 0.501f) { std::cout << "FAIL: peak=" << peak << " want <= 0.5\n"; rc = 1; }
    if(!rc) std::cout << "PASS: peak=" << peak << "\n";
    return rc;
}
