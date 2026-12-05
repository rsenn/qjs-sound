// sndobj-balance-uninitialized-delays-and-nan: a Balance of a signal that
// starts at zero has no NaN in its output. Links the (patched) sndobj
// sources directly, no QuickJS, no binding.

#include "Balance.h"
#include "Oscili.h"
#include "HarmTable.h"
#include <cmath>
#include <cstdio>

int
main() {
  HarmTable tab(10000, 1, 1);
  Oscili osc(&tab, 441.f, 10000.f);
  Balance b(&osc, &osc, 10.f);
  long bad = 0, n = 0;
  float peak = 0;

  for(int blk = 0; blk < 16; blk++) {
    osc.DoProcess();
    b.DoProcess();
    for(int i = 0; i < 256; i++, n++) {
      if(!std::isfinite(b.Output(i)))
        bad++;
      else
        peak = fmaxf(peak, fabsf(b.Output(i)));
    }
  }

  if(bad) {
    printf("FAIL %ld of %ld Balance samples are not finite\n", bad, n);
    return 1;
  }
  if(peak < 1000.f) {
    printf("FAIL Balance output is silent (peak %.1f)\n", peak);
    return 1;
  }
  printf("ok   Balance output is finite, peak %.1f\n", peak);
  return 0;
}
