// stk-fileread-wav-frames-rounded-down: a 4 frame WAV loads with 4 frames.
// Links the (patched) stk directly, no QuickJS, no binding.

#include "FileWvIn.h"
#include <cstdio>
#include <cstdint>

int
main() {
  const char* path = "stk-fileread-4frames.wav";
  uint8_t h[44] = {'R', 'I', 'F', 'F', 44, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0,
                   0x44, 0xac, 0, 0, 0x88, 0x58, 1, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a', 8, 0, 0, 0};
  int16_t pcm[4] = {1000, -1000, 2000, -2000};
  FILE* f = fopen(path, "wb");
  if(!f)
    return 1;
  fwrite(h, 1, 44, f);
  fwrite(pcm, 1, 8, f);
  fclose(f);

  int rc = 0;
  try {
    stk::FileWvIn in(path);
    if(in.getSize() != 4) {
      printf("FAIL size %lu, want 4\n", in.getSize());
      rc = 1;
    } else
      printf("ok   4 frame WAV has 4 frames\n");
  } catch(stk::StkError&) {
    printf("FAIL 4 frame WAV did not load\n");
    rc = 1;
  }
  remove(path);
  return rc;
}
