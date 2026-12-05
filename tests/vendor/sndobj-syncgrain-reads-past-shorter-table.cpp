// sndobj-syncgrain-reads-past-shorter-table: replacing the envelope of a
// sounding SyncGrain by a shorter one does not read past the new table. The
// shorter table is followed by 1e6, so a read past its end is audible in the
// output. Links the (patched) sndobj sources directly, no QuickJS, no binding.

#include "SyncGrain.h"
#include "HarmTable.h"
#include "HammingTable.h"
#include <cmath>
#include <cstdio>

// a Hamming table of L entries with L + 1 + 8192 slots, the extra ones 1e6
struct Poisoned : HammingTable {
  Poisoned(long L) : HammingTable(L, 0.5f) {
    delete[] m_table;
    m_table = new float[L + 1 + 8192];
    for(long i = 0; i < L + 1 + 8192; i++)
      m_table[i] = i > L ? 1e6f : 0.f;
    MakeTable();
  }
};

int
main() {
  HarmTable wave(1024, 1, 1);
  HammingTable env(1024, 0.5f);
  Poisoned shorter(512);
  SyncGrain g(&wave, &env, 100.f, 1.f, 1.f, 0.05f);
  float peak = 0;

  for(int b = 0; b < 40; b++) {
    g.DoProcess();
    if(b == 20)
      g.SetEnvelopeTable(&shorter);
    if(b > 20)
      for(int i = 0; i < 256; i++)
        peak = fmaxf(peak, fabsf(g.Output(i)));
  }

  if(!(peak < 100.f)) {
    printf("FAIL output after the table swap reaches %g\n", peak);
    return 1;
  }
  printf("ok   output after the table swap stays at %.2f\n", peak);
  return 0;
}
