// midifile-write-empty-track-back-on-empty-list: MidiFile::write gives a track
// without events an end-of-track event.
// Links midifile directly, no QuickJS, no binding.

#include "MidiFile.h"
#include <cstdio>
#include <sstream>
#include <string>

int
main() {
  smf::MidiFile f;
  std::ostringstream out;

  f.setTicksPerQuarterNote(480);

  if(!f.write(out)) {
    printf("FAIL write() of an empty track failed\n");
    return 1;
  }

  std::string s = out.str(), want("MTrk\x00\x00\x00\x04\x00\xff\x2f\x00", 12);

  if(s.size() != 26 || s.compare(14, 12, want) != 0) {
    printf("FAIL the track of %zu file bytes is not a lone end-of-track\n", s.size());
    return 1;
  }
  printf("ok   an empty track is written as a lone end-of-track\n");
  return 0;
}
