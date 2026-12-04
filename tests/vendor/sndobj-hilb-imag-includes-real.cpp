// sndobj-hilb-imag-includes-real: imag and real of a Hilb have the same rms.
// Links the (patched) sndobj sources directly, no QuickJS, no binding.

#include "Hilb.h"
#include "Oscili.h"
#include "HarmTable.h"
#include <cmath>
#include <cstdio>

int
main() {
  HarmTable tab(10000, 1, 1);
  Oscili osc(&tab, 441.f, 10000.f);
  Hilb h(&osc);
  double re = 0, im = 0;
  long n = 0;

  for(int b = 0; b < 24; b++) {
    osc.DoProcess();
    h.DoProcess();
    if(b < 8)
      continue;
    for(int i = 0; i < 256; i++, n++) {
      re += h.real->Output(i) * h.real->Output(i);
      im += h.imag->Output(i) * h.imag->Output(i);
    }
  }

  double ratio = sqrt(im / re);

  if(fabs(ratio - 1.0) > 0.05) {
    printf("FAIL rms(imag) / rms(real) is %.3f\n", ratio);
    return 1;
  }
  printf("ok   rms(imag) / rms(real) is %.3f\n", ratio);
  return 0;
}
