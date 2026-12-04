// stk-filewvin-size-uninitialized: getSize() of a FileWvIn without a file is 0.
// Links the (patched) stk directly, no QuickJS, no binding.

#include "FileWvIn.h"
#include <cstdio>
#include <new>

int
main() {
  // placement new into a buffer of 0xff bytes: an uninitialised member keeps that
  alignas(stk::FileWvIn) unsigned char buf[sizeof(stk::FileWvIn)];
  for(unsigned i = 0; i < sizeof(buf); i++)
    buf[i] = 0xff;

  stk::FileWvIn* in = new(buf) stk::FileWvIn();
  unsigned long n = in->getSize();
  in->~FileWvIn();

  if(n != 0) {
    printf("FAIL getSize() of an empty FileWvIn is %lu\n", n);
    return 1;
  }
  printf("ok   empty FileWvIn has size 0\n");
  return 0;
}
