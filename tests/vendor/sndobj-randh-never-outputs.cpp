// sndobj-randh-never-outputs: Randh produces non-zero sample-and-hold output.
// Links the (patched) sndobj sources directly, no QuickJS, no binding.

#include "Randh.h"
#include <cmath>
#include <cstdio>

int
main() {
  Randh r(1000.f, 1000.f);
  float peak = 0;

  for(int b = 0; b < 8; b++) {
    r.DoProcess();
    for(int i = 0; i < 256; i++)
      peak = fmaxf(peak, fabsf(r.Output(i)));
  }

  if(peak == 0.f) {
    printf("FAIL Randh output is silent\n");
    return 1;
  }
  printf("ok   Randh peak is %.1f\n", peak);
  return 0;
}
