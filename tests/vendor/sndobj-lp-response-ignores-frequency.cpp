// sndobj-lp-response-ignores-frequency: Lp(fr, bw) is a resonant low-pass at
// fr: unity gain far below, a peak at fr, little far above.
// Links the (patched) sndobj sources directly, no QuickJS, no binding.

#include "Lp.h"
#include "Oscili.h"
#include "HarmTable.h"
#include <cmath>
#include <cstdio>

static double
gain(float freq) {
  HarmTable tab(10000, 1, 1);
  Oscili osc(&tab, freq, 10000.f);
  Lp lp(1000.f, 100.f, &osc);
  double sum = 0;
  long n = 0;

  for(int b = 0; b < 60; b++) {
    osc.DoProcess();
    lp.DoProcess();
    if(b < 30)
      continue;
    for(int i = 0; i < 256; i++, n++)
      sum += lp.Output(i) * lp.Output(i);
  }
  return sqrt(sum / n) / (10000. / sqrt(2.));
}

int
main() {
  double low = gain(50.f), peak = gain(1000.f), above = gain(5000.f), off = gain(1300.f);
  int failed = 0;

  printf("gain 50 Hz %.3f, 1000 Hz %.3f, 1300 Hz %.3f, 5000 Hz %.3f\n", low, peak, off, above);

  if(low < 0.9 || low > 1.3) {
    printf("FAIL gain far below fr is %.3f, want about 1\n", low);
    failed++;
  }
  if(peak < 3 * low || peak < off) {
    printf("FAIL no resonance at fr: %.3f at 1000 Hz, %.3f at 1300 Hz\n", peak, off);
    failed++;
  }
  if(above > 0.1) {
    printf("FAIL gain at 5 * fr is %.3f, want below 0.1\n", above);
    failed++;
  }
  if(!failed)
    printf("ok   Lp is a resonant low-pass at fr\n");
  return failed ? 1 : 0;
}
