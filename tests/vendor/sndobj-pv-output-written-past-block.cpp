// sndobj-pv-output-written-past-block: PVMorph, PVFilter and PVMask set bins
// 0 and 1 of their output (not the element after the block), and PVS runs on a
// spectrum without writing past its work buffer. Run it under valgrind to see
// the invalid writes of the unpatched sources.
// Links the (patched) sndobj sources directly, no QuickJS, no binding.

#include "PVMorph.h"
#include "PVFilter.h"
#include "PVMask.h"
#include "PVS.h"
#include "HammingTable.h"
#include <cmath>
#include <cstdio>

static const int N = 1024;
static int failed;

// a spectrum frame: bin 0 and 1 carry the two values, every other bin amp 1, freq 1
static void
spectrum(SndObj& o, float b0, float b1, float amp) {
  float v[N];

  for(int i = 0; i < N; i += 2) {
    v[i] = amp;
    v[i + 1] = 1.f;
  }
  v[0] = b0;
  v[1] = b1;
  o.PushIn(v, N);
}

static void
check(const char* name, float got, float want) {
  bool ok = fabsf(got - want) < 1e-4f;

  printf("%s %s %g (want %g)\n", ok ? "ok  " : "FAIL", name, got, want);
  if(!ok)
    failed++;
}

int
main() {
  SndObj a(0, N, 44100.f), b(0, N, 44100.f);

  spectrum(a, 2.f, 4.f, 1.f);
  spectrum(b, 4.f, 8.f, 1.f);

  PVMorph morph(0.5f, 0.5f, &a, &b, 0, 0, N);
  morph.DoProcess();
  check("PVMorph bin 0", morph.Output(0), 3.f);
  check("PVMorph bin 1", morph.Output(1), 6.f);

  spectrum(a, 3.f, 5.f, 1.f);
  spectrum(b, 2.f, 4.f, 1.f);
  PVFilter filter(&a, &b, 1.f, 0, N);
  filter.DoProcess();
  check("PVFilter bin 0", filter.Output(0), 6.f);
  check("PVFilter bin 1", filter.Output(1), 20.f);

  spectrum(a, 3.f, 1.f, 1.f);
  spectrum(b, 2.f, 2.f, 0.5f);
  PVMask mask(0.5f, &a, 0, 0, N);
  mask.SetMaskInput(&b);
  mask.DoProcess();
  check("PVMask bin 0", mask.Output(0), 3.f);
  check("PVMask bin 1", mask.Output(1), 0.5f);

  HammingTable win(N, 0.5f);
  PVS pvs(&win, &a, N, 256);
  long bad = 0;

  for(int k = 0; k < 8; k++) {
    spectrum(a, 1.f, 1.f, 1.f);
    pvs.DoProcess();
    for(int i = 0; i < 256; i++)
      if(!std::isfinite(pvs.Output(i)))
        bad++;
  }
  printf("%s PVS output is finite (%ld bad)\n", bad ? "FAIL" : "ok  ", bad);
  if(bad)
    failed++;
  return failed ? 1 : 0;
}
