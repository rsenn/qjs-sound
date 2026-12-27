/* midifile reads what the native write() of the midifile module produced.
 * argv[1] is the directory midifile-write-fixture.js wrote to. */
#include "MidiFile.h"
#include <cstdio>
#include <string>

/* one file: track count, ticks per quarter and the first note-on */
static int
check(const std::string& path, int tracks, int tpq, int tick, int key, int velocity) {
  smf::MidiFile file;

  if(!file.read(path) || !file.status()) {
    printf("FAIL %s: not read\n", path.c_str());
    return 1;
  }

  if(file.getTrackCount() != tracks || file.getTicksPerQuarterNote() != tpq) {
    printf("FAIL %s: %d tracks, tpq %d\n", path.c_str(), file.getTrackCount(), file.getTicksPerQuarterNote());
    return 1;
  }

  for(int t = 0; t < file.getTrackCount(); t++)
    for(int i = 0; i < file[t].size(); i++) {
      const smf::MidiEvent& e = file[t][i];

      if(!e.isNoteOn())
        continue;

      if(e.tick == tick && e.getKeyNumber() == key && e.getVelocity() == velocity)
        return 0;

      printf("FAIL %s: note on tick %d key %d velocity %d\n", path.c_str(), e.tick, e.getKeyNumber(), e.getVelocity());
      return 1;
    }

  printf("FAIL %s: no note on\n", path.c_str());
  return 1;
}

int
main(int argc, char** argv) {
  if(argc < 2)
    return 2;

  std::string dir = argv[1];

  return check(dir + "/format0.mid", 1, 96, 0, 60, 100) + check(dir + "/format1.mid", 2, 96, 48, 64, 90) +
         check(dir + "/ppq480.mid", 1, 480, 480, 67, 80);
}
