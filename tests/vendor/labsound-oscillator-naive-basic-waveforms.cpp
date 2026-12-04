// labsound-oscillator-naive-basic-waveforms: band-limited square/sawtooth/triangle
// BUGS canonical name: labsound-oscillator-naive-basic-waveforms
// Repro: Web Audio builds the basic waveforms from Fourier tables (PeriodicWave),
// band-limited per octave. The oscillator used naive formulas: aliasing, and
// a sawtooth that fell from +1 instead of rising from 0. At 1047 Hz / 22050 Hz
// a band-limited sawtooth peaks at 0.903 (Gibbs), the naive one at 1.0.
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/OscillatorNode.h"

#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

static std::vector<float> render(lab::OscillatorType type, float f, int quanta) {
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
    osc->setType(type);
    osc->frequency()->setValue(f);
    ac->connect(dest, osc, 0, 0);
    osc->start(0.f);

    const int quantum = AudioNode::ProcessingSizeInFrames;
    auto scratch = std::make_shared<AudioBus>(1, quantum, true);
    std::vector<float> out;
    for(int q = 0; q < quanta; ++q) {
        dest->offlineRender(scratch.get(), quantum);
        const float * d = scratch->channel(0)->data();
        out.insert(out.end(), d, d + quantum);
    }
    return out;
}

static float peak(const std::vector<float> & v) {
    float p = 0.f;
    for(float x : v) p = std::max(p, std::abs(x));
    return p;
}

int main() {
    using namespace lab;
    int rc = 0;
    auto check = [&](const char * what, bool ok, float got) {
        std::cout << (ok ? "PASS" : "FAIL") << ": " << what << " (" << got << ")\n";
        if(!ok) rc = 1;
    };
    auto saw = render(OscillatorType::SAWTOOTH, 1047.f, 16);
    check("sawtooth 1047 Hz peak is the band-limited 0.903", std::abs(peak(saw) - 0.903f) < 0.01f, peak(saw));
    auto saw440 = render(OscillatorType::SAWTOOTH, 440.f, 16);
    check("sawtooth starts at 0 and rises", std::abs(saw440[0]) < 1e-3f && saw440[1] > 0.f && saw440[10] > saw440[1], saw440[10]);
    auto sq = render(OscillatorType::SQUARE, 440.f, 16);
    check("square starts positive", sq[10] > 0.5f, sq[10]);
    auto tri = render(OscillatorType::TRIANGLE, 440.f, 16);
    check("triangle peaks near 1", peak(tri) > 0.95f && peak(tri) < 1.01f && std::abs(tri[0]) < 1e-3f, peak(tri));
    return rc;
}
