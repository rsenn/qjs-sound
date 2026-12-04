// labsound-sampling-info-frame-off-by-one: the context clock is exact
// BUGS canonical name: labsound-sampling-info-frame-off-by-one
// Repro: after k offline render quanta currentSampleFrame() must be k*128
// and currentTime() k*128/sampleRate. The low bit of current_sample_frame
// doubled as the epoch index, so every odd quantum read one frame high
// (0, 129, 256, 385, ...) and automation read one sample ahead in them.
// Engine only, no QuickJS.

#include "LabSound/core/AudioBus.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/core/AudioDevice.h"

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

    const int quantum = AudioNode::ProcessingSizeInFrames;
    auto scratch = std::make_shared<AudioBus>(1, quantum, true);
    int rc = 0;
    for(int k = 0; k < 6; ++k) {
        uint64_t frame = ac->currentSampleFrame();
        double time = ac->currentTime();
        bool ok = frame == (uint64_t)k * quantum && std::abs(time - (double)frame / 22050.0) < 1e-12;
        std::cout << (ok ? "PASS" : "FAIL") << ": after " << k << " quanta frame=" << frame
                  << " want " << k * quantum << " time=" << time << "\n";
        if(!ok) rc = 1;
        dest->offlineRender(scratch.get(), quantum);
    }
    return rc;
}
