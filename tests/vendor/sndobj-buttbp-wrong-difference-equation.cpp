// sndobj-buttbp-wrong-difference-equation: the Butterworth filters have the
// textbook gain. Links the (patched) sndobj sources directly, no QuickJS.

#include "ButtLP.h"
#include "ButtHP.h"
#include "ButtBP.h"
#include "ButtBR.h"
#include "Oscili.h"
#include "HarmTable.h"
#include <cmath>
#include <cstdio>

static int failed;

static double
rms(SndObj& in, SndObj& out, Oscili& osc) {
  double sum = 0;
  long n = 0;

  for(int b = 0; b < 40; b++) {
    osc.DoProcess();
    out.DoProcess();
    if(b < 8)
      continue;
    for(int i = 0; i < 256; i++, n++)
      sum += out.Output(i) * out.Output(i);
  }
  return sqrt(sum / n);
}

static void
check(const char* name, double got, double want, double tol) {
  bool ok = fabs(got - want) <= tol;
  printf("%s %s gain %.4f (want %.4f)\n", ok ? "ok  " : "FAIL", name, got, want);
  if(!ok)
    failed++;
}

int
main() {
  HarmTable tab(10000, 1, 1);
  const double in = 10000. / sqrt(2.);
  const double f = 441.;

  {
    Oscili osc(&tab, (float)f, 10000.f);
    ButtLP lp(500.f, &osc);
    check("ButtLP 500 Hz at 441 Hz", rms(osc, lp, osc) / in, 1 / sqrt(1 + pow(f / 500, 4)), 0.02);
  }
  {
    Oscili osc(&tab, (float)f, 10000.f);
    ButtHP hp(5000.f, &osc);
    double r = f / 5000, want = r * r / sqrt(1 + r * r * r * r);

    check("ButtHP 5000 Hz at 441 Hz", rms(osc, hp, osc) / in, want, 0.005);
  }
  {
    Oscili osc(&tab, (float)f, 10000.f);
    ButtBP bp(441.f, 100.f, &osc);
    check("ButtBP 441/100 at 441 Hz", rms(osc, bp, osc) / in, 1.0, 0.03);
  }
  {
    Oscili osc(&tab, (float)f, 10000.f);
    ButtBR br(441.f, 100.f, &osc);
    check("ButtBR 441/100 at 441 Hz", rms(osc, br, osc) / in, 0.0, 0.03);
  }
  return failed ? 1 : 0;
}
