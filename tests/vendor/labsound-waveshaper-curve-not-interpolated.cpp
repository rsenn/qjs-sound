// labsound-waveshaper-curve-not-interpolated: WaveShaperNode curve lookup
// BUGS canonical name: labsound-waveshaper-curve-not-interpolated
// Repro: a constant input through a curve must read it with linear
// interpolation at (N-1)/2*(x+1), clamping outside -1..1:
//   curve {0, 1}: input 0.5 -> 0.75, input 3 -> 1, input -3 -> 0
//   curve tanh(2.5x+0.3)-tanh(0.3), 2048 points: input 0 -> 0
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/ConstantSourceNode.h"
#include "LabSound/core/WaveShaperNode.h"

#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

static float shape(const std::vector<float> & curve, float input) {
    using namespace lab;
    auto ac = std::make_shared<AudioContext>(true, true);
    AudioStreamConfig inCfg, outCfg;
    outCfg.device_index = -1;
    outCfg.desired_channels = 1;
    outCfg.desired_samplerate = 44100;
    auto device = std::make_shared<AudioDevice_Null>(inCfg, outCfg);
    auto dest = std::make_shared<AudioDestinationNode>(*ac, device);
    device->setDestinationNode(dest);
    ac->setDestinationNode(dest);

    auto src = std::make_shared<ConstantSourceNode>(*ac.get());
    src->offset()->setValue(input);
    auto shaper = std::make_shared<WaveShaperNode>(*ac.get());
    std::vector<float> c = curve;
    shaper->setCurve(c);
    ac->connect(shaper, src, 0, 0);
    ac->connect(dest, shaper, 0, 0);
    src->start(0.0f);

    const int quantum = AudioNode::ProcessingSizeInFrames;
    auto scratch = std::make_shared<AudioBus>(1, quantum, true);
    float last = 0.f;
    for(int q = 0; q < 400; ++q) {
        dest->offlineRender(scratch.get(), quantum);
        last = scratch->channel(0)->data()[quantum - 1];
    }
    return last;
}

int main() {
    int rc = 0;
    auto check = [&](const char * what, float got, float want) {
        bool ok = std::abs(got - want) < 1e-4f;
        std::cout << (ok ? "PASS" : "FAIL") << ": " << what << " got=" << got << " want=" << want << "\n";
        if(!ok) rc = 1;
    };
    std::vector<float> two{0.f, 1.f};
    check("2 points, input 0.5", shape(two, 0.5f), 0.75f);
    check("2 points, input 3", shape(two, 3.f), 1.f);
    check("2 points, input -3", shape(two, -3.f), 0.f);

    std::vector<float> tanh_curve(2048);
    for(size_t i = 0; i < tanh_curve.size(); ++i) {
        double x = 2.0 * i / (tanh_curve.size() - 1) - 1.0;
        tanh_curve[i] = (float)(std::tanh(2.5 * x + 0.3) - std::tanh(0.3));
    }
    check("2048 points, input 0", shape(tanh_curve, 0.f), 0.f);
    return rc;
}
