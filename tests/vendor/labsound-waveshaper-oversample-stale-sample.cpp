// labsound-waveshaper-oversample-stale-sample: WaveShaperNode oversampling
// Repro: a 440 Hz sine through gain 1, then gain 0, into a 2x or 4x
// shaper whose curve maps 0 to 0 but has a non-zero fixed point
// (tanh(2.5x+0.3)-tanh(0.3)) must fall silent. Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/GainNode.h"
#include "LabSound/core/OscillatorNode.h"
#include "LabSound/core/WaveShaperNode.h"

#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

static float tail_peak(lab::OverSampleType os) {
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
    osc->frequency()->setValue(440.f);
    osc->setType(SINE);
    auto gain = std::make_shared<GainNode>(*ac.get());
    gain->gain()->setValue(0.5f);
    auto shaper = std::make_shared<WaveShaperNode>(*ac.get());
    std::vector<float> curve(2048);
    for(size_t i = 0; i < curve.size(); ++i) {
        double x = 2.0 * i / (curve.size() - 1) - 1.0;
        curve[i] = (float)(std::tanh(2.5 * x + 0.3) - std::tanh(0.3));
    }
    shaper->setCurve(curve);
    shaper->setOversample(os);
    ac->connect(gain, osc, 0, 0);
    ac->connect(shaper, gain, 0, 0);
    ac->connect(dest, shaper, 0, 0);
    osc->start(0.0f);

    const int quantum = AudioNode::ProcessingSizeInFrames;
    auto scratch = std::make_shared<AudioBus>(1, quantum, true);
    float peak = 0.f;
    for(int q = 0; q < 128; ++q) {
        if(q == 16) gain->gain()->setValue(0.f);
        dest->offlineRender(scratch.get(), quantum);
        if(q >= 96)
            for(int i = 0; i < quantum; ++i)
                peak = std::max(peak, std::abs(scratch->channel(0)->data()[i]));
    }
    return peak;
}

int main() {
    int rc = 0;
    for(auto os : {lab::OverSampleType::_2X, lab::OverSampleType::_4X}) {
        float p = tail_peak(os);
        bool ok = p < 5e-3f; // curve(0) via nearest index is ~1e-3, the stale sample was ~0.2
        std::cout << (ok ? "PASS" : "FAIL") << ": oversample="
                  << (os == lab::OverSampleType::_2X ? "2x" : "4x") << " tail peak=" << p << "\n";
        if(!ok) rc = 1;
    }
    return rc;
}
