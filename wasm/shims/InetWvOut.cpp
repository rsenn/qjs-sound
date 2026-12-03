// InetWvOut for the browser: the real InetWvOut.h and the native packetising and byte order, with the socket replaced by
// the page's WebSocket (qjs-net-lib.js). One InetWvOut connection at a time; protocol only reaches the page, which may
// choose a URL by it. soket_ is not used: connected-ness is the connected_ flag below.
#include "InetWvOut.h"
#include <sstream>

extern "C" {
int qjs_net_open(int slot, int protocol, int port, const char* host);
void qjs_net_close(int slot);
int qjs_net_send(const void* data, int size);
}

namespace stk {

static const InetWvOut* connected_out = nullptr;

InetWvOut::InetWvOut(unsigned long packetFrames) : buffer_(0), soket_(0), bufferFrames_(packetFrames), bufferBytes_(0) {}

InetWvOut::InetWvOut(int port, Socket::ProtocolType protocol, std::string hostname, unsigned int nChannels, Stk::StkFormat format, unsigned long packetFrames)
    : buffer_(0), soket_(0), bufferFrames_(packetFrames), bufferBytes_(0) {
  connect(port, protocol, hostname, nChannels, format);
}

InetWvOut::~InetWvOut() {
  disconnect();
  if(buffer_)
    delete[] buffer_;
}

void InetWvOut::connect(int port, Socket::ProtocolType protocol, std::string hostname, unsigned int nChannels, Stk::StkFormat format) {
  if(connected_out)
    disconnect();

  if(nChannels == 0) {
    oStream_ << "InetWvOut::connect: the channel argument must be greater than zero!";
    handleError(StkError::FUNCTION_ARGUMENT);
  }

  if(format == STK_SINT8)
    dataBytes_ = 1;
  else if(format == STK_SINT16)
    dataBytes_ = 2;
  else if(format == STK_SINT32 || format == STK_FLOAT32)
    dataBytes_ = 4;
  else if(format == STK_FLOAT64)
    dataBytes_ = 8;
  else {
    oStream_ << "InetWvOut::connect: unknown data type specified.";
    handleError(StkError::FUNCTION_ARGUMENT);
  }

  dataType_ = format;

  if(qjs_net_open(1, (int)protocol, port, hostname.c_str())) {
    oStream_ << "InetWvOut::connect: could not open the WebSocket (run it in the web/ worker, with a peer listening)";
    handleError(StkError::PROCESS_SOCKET);
  }

  connected_out = this;
  data_.resize(bufferFrames_, nChannels);

  unsigned long bufferBytes = dataBytes_ * bufferFrames_ * nChannels;
  if(bufferBytes > bufferBytes_) {
    if(buffer_)
      delete[] buffer_;
    buffer_ = (char*)new char[bufferBytes];
    bufferBytes_ = bufferBytes;
  }

  frameCounter_ = 0;
  bufferIndex_ = 0;
  iData_ = 0;
}

void InetWvOut::disconnect(void) {
  if(connected_out == this) {
    writeData(bufferIndex_);
    qjs_net_close(1);
    connected_out = nullptr;
  }
}

void InetWvOut::writeData(unsigned long frames) {
  unsigned long samples = frames * data_.channels();

  if(dataType_ == STK_SINT8) {
    signed char* ptr = (signed char*)buffer_;
    for(unsigned long k = 0; k < samples; k++) {
      this->clipTest(data_[k]);
      *ptr++ = (signed char)(data_[k] * 127.0);
    }
  } else if(dataType_ == STK_SINT16) {
    SINT16* ptr = (SINT16*)buffer_;
    for(unsigned long k = 0; k < samples; k++) {
      this->clipTest(data_[k]);
      *ptr = (SINT16)(data_[k] * 32767.0);
#ifdef __LITTLE_ENDIAN__
      swap16((unsigned char*)ptr);
#endif
      ptr++;
    }
  } else if(dataType_ == STK_SINT32) {
    SINT32* ptr = (SINT32*)buffer_;
    for(unsigned long k = 0; k < samples; k++) {
      this->clipTest(data_[k]);
      *ptr = (SINT32)(data_[k] * 2147483647.0);
#ifdef __LITTLE_ENDIAN__
      swap32((unsigned char*)ptr);
#endif
      ptr++;
    }
  } else if(dataType_ == STK_FLOAT32) {
    FLOAT32* ptr = (FLOAT32*)buffer_;
    for(unsigned long k = 0; k < samples; k++) {
      this->clipTest(data_[k]);
      *ptr = (FLOAT32)data_[k];
#ifdef __LITTLE_ENDIAN__
      swap32((unsigned char*)ptr);
#endif
      ptr++;
    }
  } else if(dataType_ == STK_FLOAT64) {
    FLOAT64* ptr = (FLOAT64*)buffer_;
    for(unsigned long k = 0; k < samples; k++) {
      this->clipTest(data_[k]);
      *ptr = (FLOAT64)data_[k];
#ifdef __LITTLE_ENDIAN__
      swap64((unsigned char*)ptr);
#endif
      ptr++;
    }
  }

  if(samples && qjs_net_send(buffer_, dataBytes_ * samples) < 0) {
    oStream_ << "InetWvOut: connection to socket server failed!";
    handleError(StkError::PROCESS_SOCKET);
  }
}

void InetWvOut::incrementFrame(void) {
  frameCounter_++;
  bufferIndex_++;

  if(bufferIndex_ == bufferFrames_) {
    writeData(bufferFrames_);
    bufferIndex_ = 0;
    iData_ = 0;
  }
}

void InetWvOut::tick(const StkFloat sample) {
  if(connected_out != this)
    return;

  unsigned int nChannels = data_.channels();
  StkFloat input = sample;

  clipTest(input);
  for(unsigned int j = 0; j < nChannels; j++)
    data_[iData_++] = input;

  this->incrementFrame();
}

void InetWvOut::tick(const StkFrames& frames) {
  if(connected_out != this)
    return;

  unsigned int j, nChannels = data_.channels();
  unsigned int iFrames = 0;

  for(unsigned int i = 0; i < frames.frames(); i++) {
    for(j = 0; j < nChannels; j++) {
      data_[iData_] = frames[iFrames++];
      clipTest(data_[iData_++]);
    }
    this->incrementFrame();
  }
}

} // namespace stk
