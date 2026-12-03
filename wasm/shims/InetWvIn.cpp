// InetWvIn for the browser: the real InetWvIn.h and the native sample conversion, with the TCP/UDP socket and its input
// thread replaced by a ring the page's WebSocket fills (qjs-net-lib.js). One InetWvIn connection at a time.
//
// listen() has no server end in a browser: it opens a WebSocket to the page's host on `port` and blocks until it is
// open (like a TCP listen blocks until a peer connects); the WebSocket server sends the stream.
#include "InetWvIn.h"
#include <sstream>

extern "C" {
int qjs_net_open(int slot, int protocol, int port, const char* host);
void qjs_net_close(int slot);
int qjs_net_read(void* data, int size, int wait);
int qjs_net_available(void);
}

namespace stk {

InetWvIn::InetWvIn(unsigned long bufferFrames, unsigned int nBuffers)
    : soket_(0), buffer_(0), bufferFrames_(bufferFrames), bufferBytes_(0), nBuffers_(nBuffers), connected_(false) {
  threadInfo_.finished = true; // no input thread
  threadInfo_.object = (void*)this;
}

InetWvIn::~InetWvIn() {
  if(connected_)
    qjs_net_close(0);
  connected_ = false;
  if(buffer_)
    delete[] buffer_;
}

void InetWvIn::listen(int port, unsigned int nChannels, Stk::StkFormat format, Socket::ProtocolType protocol) {
  if(nChannels < 1) {
    oStream_ << "InetWvIn()::listen(): the channel argument must be greater than zero.";
    handleError(StkError::FUNCTION_ARGUMENT);
  }

  if(format == STK_SINT16)
    dataBytes_ = 2;
  else if(format == STK_SINT32 || format == STK_FLOAT32)
    dataBytes_ = 4;
  else if(format == STK_FLOAT64)
    dataBytes_ = 8;
  else if(format == STK_SINT8)
    dataBytes_ = 1;
  else {
    oStream_ << "InetWvIn(): unknown data type specified!";
    handleError(StkError::FUNCTION_ARGUMENT);
  }

  dataType_ = format;

  // readData() assembles one block of data_ at a time
  unsigned long bufferBytes = bufferFrames_ * nChannels * dataBytes_;
  if(bufferBytes > bufferBytes_) {
    if(buffer_)
      delete[] buffer_;
    buffer_ = (char*)new char[bufferBytes];
    bufferBytes_ = bufferBytes;
  }

  data_.resize(bufferFrames_, nChannels);
  lastFrame_.resize(1, nChannels, 0.0);
  bufferCounter_ = 0;
  bytesFilled_ = 0;

  if(connected_)
    qjs_net_close(0);

  if(qjs_net_open(0, (int)protocol, port, "")) {
    oStream_ << "InetWvIn::listen(): could not open the WebSocket (run it in the web/ worker, with a peer serving the stream)";
    handleError(StkError::PROCESS_SOCKET);
  }

  connected_ = true;
}

// no thread here: the page fills the ring
void InetWvIn::receive(void) {}

// Waits for a full block like the native one does, then converts it from big-endian
int InetWvIn::readData(void) {
  unsigned long bytes = data_.size() * dataBytes_;
  int got = connected_ ? qjs_net_read(buffer_, (int)bytes, 1) : -1;

  if(got <= 0) {
    connected_ = false;
    return 0;
  }

  // a closed stream ends with a partial block: convert what there is
  bytes = (unsigned long)got;

  StkFloat gain;
  long samples = bytes / dataBytes_;

  if(dataType_ == STK_SINT16) {
    gain = 1.0 / 32767.0;
    SINT16* buf = (SINT16*)buffer_;
    for(int i = 0; i < samples; i++) {
#ifdef __LITTLE_ENDIAN__
      swap16((unsigned char*)buf);
#endif
      data_[i] = (StkFloat)*buf++;
      data_[i] *= gain;
    }
  } else if(dataType_ == STK_SINT32) {
    gain = 1.0 / 2147483647.0;
    SINT32* buf = (SINT32*)buffer_;
    for(int i = 0; i < samples; i++) {
#ifdef __LITTLE_ENDIAN__
      swap32((unsigned char*)buf);
#endif
      data_[i] = (StkFloat)*buf++;
      data_[i] *= gain;
    }
  } else if(dataType_ == STK_FLOAT32) {
    FLOAT32* buf = (FLOAT32*)buffer_;
    for(int i = 0; i < samples; i++) {
#ifdef __LITTLE_ENDIAN__
      swap32((unsigned char*)buf);
#endif
      data_[i] = (StkFloat)*buf++;
    }
  } else if(dataType_ == STK_FLOAT64) {
    FLOAT64* buf = (FLOAT64*)buffer_;
    for(int i = 0; i < samples; i++) {
#ifdef __LITTLE_ENDIAN__
      swap64((unsigned char*)buf);
#endif
      data_[i] = (StkFloat)*buf++;
    }
  } else if(dataType_ == STK_SINT8) {
    gain = 1.0 / 127.0;
    signed char* buf = (signed char*)buffer_;
    for(int i = 0; i < samples; i++) {
      data_[i] = (StkFloat)*buf++;
      data_[i] *= gain;
    }
  }

  return samples / data_.channels();
}

bool InetWvIn::isConnected(void) { return qjs_net_available() > 0 || bufferCounter_ > 0 || connected_; }

StkFloat InetWvIn::tick(unsigned int channel) {
  if(!connected_ && qjs_net_available() == 0 && bufferCounter_ == 0)
    return 0.0;

  if(bufferCounter_ == 0)
    bufferCounter_ = readData();

  if(bufferCounter_ == 0)
    return 0.0;

  unsigned int nChannels = lastFrame_.channels();
  long index = (bufferFrames_ - bufferCounter_) * nChannels;

  for(unsigned int i = 0; i < nChannels; i++)
    lastFrame_[i] = data_[index++];

  bufferCounter_--;
  if(bufferCounter_ < 0)
    bufferCounter_ = 0;

  return lastFrame_[channel];
}

StkFrames& InetWvIn::tick(StkFrames& frames, unsigned int channel) {
  if(!connected_ && qjs_net_available() == 0 && bufferCounter_ == 0)
    return frames;

  StkFloat* samples = &frames[channel];
  unsigned int j, hop = frames.channels() - data_.channels();

  for(unsigned int i = 0; i < frames.frames(); i++, samples += hop) {
    this->tick();
    for(j = 0; j < lastFrame_.channels(); j++)
      *samples++ = lastFrame_[j];
  }

  return frames;
}

} // namespace stk
