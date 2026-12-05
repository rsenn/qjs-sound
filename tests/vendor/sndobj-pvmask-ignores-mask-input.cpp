// sndobj-pvmask-ignores-mask-input: the PVMask constructor taking a mask
// SndObj connects it, so process() works without a gain modulator.
// Links the (patched) sndobj sources directly, no QuickJS, no binding.

#include "PVMask.h"
#include <cmath>
#include <cstdio>

static const int N = 1024;

static void
spectrum(SndObj& o, float amp0, float amp) {
  float v[N];

  for(int i = 0; i < N; i += 2) {
    v[i] = amp;
    v[i + 1] = 1.f;
  }
  v[0] = amp0;
  o.PushIn(v, N);
}

int
main() {
  SndObj in(0, N, 44100.f), mask(0, N, 44100.f);

  spectrum(in, 3.f, 1.f);
  spectrum(mask, 2.f, 0.5f);

  PVMask m(0.5f, &in, &mask, 0, N);
  short r = m.DoProcess();

  if(!r || m.GetError()) {
    printf("FAIL PVMask(gain, in, mask).DoProcess() returned %d, error %d\n", r, m.GetError());
    return 1;
  }
  // bin 0: 3 > mask 2 passes; bin 2: 1 > mask 0.5 passes
  if(fabsf(m.Output(0) - 3.f) > 1e-4f || fabsf(m.Output(2) - 1.f) > 1e-4f) {
    printf("FAIL PVMask output %g, %g\n", m.Output(0), m.Output(2));
    return 1;
  }
  printf("ok   PVMask uses its mask input\n");
  return 0;
}
