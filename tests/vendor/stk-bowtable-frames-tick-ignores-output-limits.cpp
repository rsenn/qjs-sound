// stk-bowtable-frames-tick-ignores-output-limits: the StkFrames tick of a
// BowTable applies minOutput/maxOutput like tick(StkFloat).
// Links the (patched) stk directly, no QuickJS, no binding.

#include "BowTable.h"
#include <cmath>
#include <cstdio>

int
main() {
  stk::BowTable t;
  double want = t.tick(0.0);
  stk::StkFrames f(1, 1);
  f[0] = 0.0;
  t.tick(f);

  if(std::fabs(f[0] - want) > 1e-9) {
    printf("FAIL frames tick %g, scalar tick %g\n", (double)f[0], want);
    return 1;
  }
  printf("ok   frames tick matches scalar tick (%g)\n", want);
  return 0;
}
