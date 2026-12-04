// labsound-delay-loop-sampled-source-channels: delay loop fed by a buffer source
// BUGS canonical name: labsound-delay-loop-sampled-source-channels
// Repro: noise buffer source + sine -> gain -> delay (loop: delay -> gain 0 ->
// delay) -> wet gain 1 -> destination must be audible. A buffer source
// reported 2 output channels until its first quantum although the buffer is
// mono; the channel count then ping-ponged 1 <-> 2 around the delay loop
// every quantum and the mismatched buses were zeroed: silence.
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"
#include "LabSound/core/AudioSetting.h"
#include "LabSound/core/DelayNode.h"
#include "LabSound/core/GainNode.h"
#include "LabSound/core/OscillatorNode.h"
#include "LabSound/core/SampledAudioNode.h"
#include "LabSound/extended/AudioContextLock.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>

static float run(int bufferChannels) {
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

    auto sine = std::make_shared<OscillatorNode>(*ac.get());
    sine->frequency()->setValue(110.f);
    sine->setType(SINE);
    auto bus = std::make_shared<AudioBus>(bufferChannels, 17640, true);
    for(int c = 0; c < bufferChannels; ++c)
        for(int i = 0; i < 17640; ++i)
            bus->channel(c)->mutableData()[i] = (std::rand() / (float)RAND_MAX * 2 - 1) * 0.5f;
    auto noise = std::make_shared<SampledAudioNode>(*ac.get());
    {
        ContextRenderLock r(ac.get(), "test");
        noise->setBus(r, bus);
    }

    auto in = std::make_shared<GainNode>(*ac.get());
    auto dry = std::make_shared<GainNode>(*ac.get());
    dry->gain()->setValue(0.f);
    auto wet = std::make_shared<GainNode>(*ac.get());
    auto fb = std::make_shared<GainNode>(*ac.get());
    fb->gain()->setValue(0.f);
    auto out = std::make_shared<GainNode>(*ac.get());
    auto delay = std::make_shared<DelayNode>(*ac.get(), 0.5);
    delay->delayTime()->setFloat(0.05f);

    ac->connect(in, noise, 0, 0);
    ac->connect(in, sine, 0, 0);
    ac->connect(dry, in, 0, 0);
    ac->connect(out, dry, 0, 0);
    ac->connect(delay, in, 0, 0);
    ac->connect(wet, delay, 0, 0);
    ac->connect(out, wet, 0, 0);
    ac->connect(fb, delay, 0, 0);
    ac->connect(delay, fb, 0, 0);
    ac->connect(dest, out, 0, 0);
    noise->schedule(0);
    sine->start(0.f);
    sine->stop(0.8f);

    auto scratch = std::make_shared<AudioBus>(1, 128, true);
    float peak = 0.f;
    for(int q = 0; q < 100; ++q) {
        dest->offlineRender(scratch.get(), 128);
        for(int i = 0; i < 128; ++i)
            peak = std::max(peak, std::abs(scratch->channel(0)->data()[i]));
    }
    return peak;
}

int main() {
    int rc = 0;
    for(int ch : {1, 2}) {
        float p = run(ch);
        bool ok = p > 0.5f;
        std::cout << (ok ? "PASS" : "FAIL") << ": " << ch << "-channel buffer, wet peak=" << p << "\n";
        if(!ok) rc = 1;
    }
    return rc;
}
