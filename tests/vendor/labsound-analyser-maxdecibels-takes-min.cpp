// labsound-analyser-maxdecibels-takes-min: AnalyserNode::setMaxDecibels
// BUGS canonical name: labsound-analyser-maxdecibels-takes-min
// Repro: set min and max to different values, each must read back its own.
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

    // the fftSize change rebuilds the analyser and restores both
    an.setMaxDecibels(-10);
    {
        lab::ContextRenderLock r(&ac, "test");
        an.setFftSize(r, 512);
    }
    rc |= check("maxDecibels after fftSize", an.maxDecibels(), -10);
    return rc;
}
