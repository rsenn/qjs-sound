// sndobj-envtable-notetable-unwritten-entries: the tail of an EnvTable whose
// segment lengths do not fill it and the guard point of a NoteTable are
// written. Links the (patched) sndobj sources directly, no QuickJS.

#include "EnvTable.h"
#include "NoteTable.h"
#include <cmath>
#include <cstdio>

int
main() {
  int failed = 0;

  // poison the heap block the table will reuse
  for(int i = 0; i < 4; i++) {
    float* p = new float[1002];
    for(int j = 0; j < 1002; j++)
      p[j] = 7.f;
    delete[] p;
  }

  float points[2] = {1.f, 0.f}, lengths[2] = {1.f, 1.f};
  EnvTable env(1001, 2, 0.f, points, lengths);
  float* t = env.GetTable();

  for(int i = 0; i <= 1001; i++)
    if(!(t[i] >= 0.f && t[i] <= 1.f)) {
      printf("FAIL EnvTable[%d] = %g is outside [0, 1]\n", i, t[i]);
      failed++;
      break;
    }
  if(t[1000] != 0.f || t[1001] != 0.f) {
    printf("FAIL EnvTable tail is %g, guard %g, want 0\n", t[1000], t[1001]);
    failed++;
  } else
    printf("ok   EnvTable tail and guard hold the end value\n");

  NoteTable notes(69, 81, 440.f, 880.f);
  float* n = notes.GetTable();

  if(n[127] != n[126]) {
    printf("FAIL NoteTable guard %g differs from the last note %g\n", n[127], n[126]);
    failed++;
  } else
    printf("ok   NoteTable guard point is written (%.2f)\n", n[127]);
  return failed ? 1 : 0;
}
