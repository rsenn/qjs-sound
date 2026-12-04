// labsound-oscillator-frequency-dezippered: oscillator plays the set frequency
// BUGS canonical name: labsound-oscillator-frequency-dezippered
// Repro: sine, frequency.value = f set before start(0), no automation: the
// rising zero crossings over the first 0.37 s must be f * 0.37 +- 1. The
// oscillator read the dezippered value, which starts at the default 440 Hz
// and creeps towards f (880 Hz gave -5.6%, 3000 Hz -9.4% over 1 s).
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/OscillatorNode.h"

#include <cmath>
#include <iostream>
#include <memory>

static int crossings(float f, int quanta) {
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

    auto osc = std::make_shared<OscillatorNode>(*ac.get());
    osc->setType(SINE);
    osc->frequency()->setValue(f);
    ac->connect(dest, osc, 0, 0);
    osc->start(0.f);

    const int quantum = AudioNode::ProcessingSizeInFrames;
    auto scratch = std::make_shared<AudioBus>(1, quantum, true);
    int n = 0;
    float prev = 0.f;
    for(int q = 0; q < quanta; ++q) {
        dest->offlineRender(scratch.get(), quantum);
        const float * d = scratch->channel(0)->data();
        for(int i = 0; i < quantum; ++i) {
            if(prev <= 0.f && d[i] > 0.f) ++n;
            prev = d[i];
        }
    }
    return n;
}

int main() {
    int rc = 0;
    const int quanta = 64;
    const double seconds = quanta * 128 / 22050.0;
    for(float f : {440.f, 880.f, 1319.f, 3000.f}) {
        int n = crossings(f, quanta);
        double want = f * seconds;
        bool ok = std::abs(n - want) <= 1.5;
        std::cout << (ok ? "PASS" : "FAIL") << ": " << f << " Hz crossings=" << n << " want " << want << "\n";
        if(!ok) rc = 1;
    }
    return rc;
}
