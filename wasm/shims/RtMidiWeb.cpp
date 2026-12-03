// Web MIDI backend of RtMidi, see RtMidiWeb.h. The JS side is qjs-midi-lib.js.
#include "RtMidiWeb.h"

extern "C" {
int qjs_midi_count(int out);
int qjs_midi_name(int out, int index, char* buffer, int capacity);
int qjs_midi_pop(unsigned char* buffer, int capacity, int port, double* delta);
void qjs_midi_flush(void);
void qjs_midi_send(int port, const unsigned char* message, int size);
}

static std::string midi_port_name(int out, unsigned int index) {
  char name[256];
  int n = qjs_midi_name(out, (int)index, name, sizeof(name));

  return n < 0 ? std::string() : std::string(name, n);
}

MidiInWeb::MidiInWeb(const std::string&, unsigned int queueSizeLimit) : MidiInApi(queueSizeLimit), port_(-2) {}

void MidiInWeb::openPort(unsigned int portNumber, const std::string&) {
  if(portNumber >= getPortCount()) {
    errorString_ = "MidiInWeb::openPort: the 'portNumber' argument is invalid.";
    error(RtMidiError::INVALID_PARAMETER, errorString_);
    return;
  }

  qjs_midi_flush();
  port_ = (int)portNumber;
  connected_ = true;
}

void MidiInWeb::openVirtualPort(const std::string&) {
  qjs_midi_flush();
  port_ = -1;
}

void MidiInWeb::closePort(void) {
  port_ = -2;
  connected_ = false;
}

unsigned int MidiInWeb::getPortCount(void) { return (unsigned int)qjs_midi_count(0); }

std::string MidiInWeb::getPortName(unsigned int portNumber) { return midi_port_name(0, portNumber); }

// ignoreFlags: 1 sysex, 2 timing (0xF1, 0xF8), 4 active sensing (0xFE)
double MidiInWeb::getMessage(std::vector<unsigned char>* message) {
  unsigned char buffer[256];
  double delta = 0.0;

  message->clear();

  if(port_ == -2)
    return 0.0;

  for(;;) {
    int n = qjs_midi_pop(buffer, sizeof(buffer), port_, &delta);

    if(n <= 0)
      return 0.0;

    unsigned char status = buffer[0], flags = inputData_.ignoreFlags;

    if((status == 0xF0 && (flags & 1)) || ((status == 0xF1 || status == 0xF8) && (flags & 2)) || (status == 0xFE && (flags & 4)))
      continue;

    message->assign(buffer, buffer + n);
    return delta;
  }
}

MidiOutWeb::MidiOutWeb(const std::string&) : port_(-2) {}

void MidiOutWeb::openPort(unsigned int portNumber, const std::string&) {
  if(portNumber >= getPortCount()) {
    errorString_ = "MidiOutWeb::openPort: the 'portNumber' argument is invalid.";
    error(RtMidiError::INVALID_PARAMETER, errorString_);
    return;
  }

  port_ = (int)portNumber;
  connected_ = true;
}

void MidiOutWeb::openVirtualPort(const std::string&) { port_ = -1; }

void MidiOutWeb::closePort(void) {
  port_ = -2;
  connected_ = false;
}

unsigned int MidiOutWeb::getPortCount(void) { return (unsigned int)qjs_midi_count(1); }

std::string MidiOutWeb::getPortName(unsigned int portNumber) { return midi_port_name(1, portNumber); }

// no open port: silently dropped, like the ALSA backend
void MidiOutWeb::sendMessage(const unsigned char* message, size_t size) {
  if(port_ != -2 && size)
    qjs_midi_send(port_, message, (int)size);
}
