// midifile-meta-length-second-vlq-byte-0x80: MidiFile::read takes a meta event
// whose length has 0x80 as second byte (81 80 00 = 16384).
// Links midifile directly, no QuickJS, no binding.

#include "MidiFile.h"
#include <cstdio>
#include <sstream>
#include <string>

int
main() {
  std::string track("\x00\xff\x01\x81\x80\x00", 6);
  track += std::string(16384, 'a');
  track += std::string("\x00\xff\x2f\x00", 4);

  std::string file("MThd\x00\x00\x00\x06\x00\x00\x00\x01\x01\xe0MTrk", 18);
  for(int shift = 24; shift >= 0; shift -= 8)
    file += (char)(track.size() >> shift);
  file += track;

  std::istringstream in(file);
  smf::MidiFile f;

  if(!f.read(in) || f[0].size() != 2 || f[0][0].size() != 16384 + 5) {
    printf("FAIL a text meta of 16384 bytes is not read whole\n");
    return 1;
  }
  printf("ok   a text meta of 16384 bytes is read whole\n");
  return 0;
}
