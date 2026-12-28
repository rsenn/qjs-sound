// labsound-analyser-maxdecibels-takes-min: AnalyserNode settings
// BUGS canonical names: labsound-analyser-maxdecibels-takes-min,
//                       labsound-analyser-fftsize-resets-smoothing
// Repro: each setting reads back its own value, also after a fftSize change.
// Engine only, no QuickJS.

#include "LabSound/core/AnalyserNode.h"
#include "LabSound/core/AudioContext.h"
#include "LabSound/extended/AudioContextLock.h"

#include <iostream>

static int check(const char* what, double got, double want) {
    bool ok = got == want;
    std::cout << (ok ? "PASS" : "FAIL") << ": " << what << "=" << got << " want " << want << "\n";
    return ok ? 0 : 1;
}

int main() {
    lab::AudioContext ac(true, true);
    lab::AnalyserNode an(ac);
    int rc = 0;

    an.setMinDecibels(-90);
    an.setMaxDecibels(-20);
    rc |= check("minDecibels", an.minDecibels(), -90);
    rc |= check("maxDecibels", an.maxDecibels(), -20);

    // the fftSize change rebuilds the analyser and restores the settings
    an.setMaxDecibels(-10);
    an.setSmoothingTimeConstant(0.5);
    {
        lab::ContextRenderLock r(&ac, "test");
        an.setFftSize(r, 512);
    }
    rc |= check("maxDecibels after fftSize", an.maxDecibels(), -10);
    rc |= check("smoothingTimeConstant after fftSize", an.smoothingTimeConstant(), 0.5);
    return rc;
}
