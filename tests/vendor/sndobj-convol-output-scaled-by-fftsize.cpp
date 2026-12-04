// sndobj-convol-output-scaled-by-fftsize: Convol with scale 1 equals the
// direct convolution, up to the latency, in peak level.
// Links the (patched) sndobj sources directly, no QuickJS, no binding.

#include "Convol.h"
#include "Oscili.h"
#include "HarmTable.h"
#include "HammingTable.h"
#include <cmath>
#include <cstdio>
#include <vector>

int
main() {
  const int L = 8, blocks = 16, N = 256 * blocks;
  HarmTable tab(10000, 1, 1);
  HammingTable imp(L, 0.f);
  Oscili osc(&tab, 441.f, 1.f);
  Convol cv(&imp, &osc, 1.f);
  std::vector<float> x, y;

  for(int b = 0; b < blocks; b++) {
    osc.DoProcess();
    cv.DoProcess();
    for(int i = 0; i < 256; i++) {
      x.push_back(osc.Output(i));
      y.push_back(cv.Output(i));
    }
  }

  double dmax = 0, cmax = 0;

  for(int n = 0; n < N; n++) {
    double s = 0;
    for(int k = 0; k < L && k <= n; k++)
      s += imp.Lookup(k) * x[n - k];
    dmax = fmax(dmax, fabs(s));
    if(n > 512)
      cmax = fmax(cmax, fabs(y[n]));
  }

  double ratio = cmax / dmax;

  if(fabs(ratio - 1.0) > 0.1) {
    printf("FAIL peak(Convol) / peak(direct) is %.3f\n", ratio);
    return 1;
  }
  printf("ok   peak(Convol) / peak(direct) is %.3f\n", ratio);
  return 0;
}
