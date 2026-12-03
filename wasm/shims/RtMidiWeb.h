// Web MIDI backend of RtMidi for the wasm build: MidiInWeb and MidiOutWeb, picked by the build-tree copy of
// RtMidi.cpp (rtmidi-web.patch) where the vendored one picks its dummy backend.
//
// Ports are the browser's, numbered as the page lists them (web/midi.js): input 0 is the page keyboard,
// output 0 the page's MIDI log, the rest are real Web MIDI devices. openVirtualPort has no browser meaning:
// an input listens to every port, an output sends to every port.
#pragma once

#include "RtMidi.h"

class MidiInWeb : public MidiInApi {
 public:
  MidiInWeb(const std::string& clientName, unsigned int queueSizeLimit);
  ~MidiInWeb(void) {}

  // there is no RtMidi::Api value for Web MIDI; the dummy one is the closest "no native backend"
  RtMidi::Api getCurrentApi(void) { return RtMidi::RTMIDI_DUMMY; }
  void openPort(unsigned int portNumber, const std::string& portName);
  void openVirtualPort(const std::string& portName);
  void closePort(void);
  void setClientName(const std::string&) {}
  void setPortName(const std::string&) {}
  unsigned int getPortCount(void);
  std::string getPortName(unsigned int portNumber);
  double getMessage(std::vector<unsigned char>* message);

 protected:
  void initialize(const std::string&) {}

 private:
  int port_; // -2 closed, -1 every port, else the port number
};

class MidiOutWeb : public MidiOutApi {
 public:
  MidiOutWeb(const std::string& clientName);
  ~MidiOutWeb(void) {}

  RtMidi::Api getCurrentApi(void) { return RtMidi::RTMIDI_DUMMY; }
  void openPort(unsigned int portNumber, const std::string& portName);
  void openVirtualPort(const std::string& portName);
  void closePort(void);
  void setClientName(const std::string&) {}
  void setPortName(const std::string&) {}
  unsigned int getPortCount(void);
  std::string getPortName(unsigned int portNumber);
  void sendMessage(const unsigned char* message, size_t size);

 protected:
  void initialize(const std::string&) {}

 private:
  int port_; // -2 closed, -1 every port, else the port number
};
