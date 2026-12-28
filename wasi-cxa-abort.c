/**
 * @file wasi-cxa-abort.c
 *
 * c++ 'throw' on WASI, built without -fwasm-exceptions: no handler can
 * ever run, so abort. LabSound and STK contain 'throw' statements
 */
#include <stdio.h>
#include <stdlib.h>

void*
__cxa_allocate_exception(size_t size) {
  void* ptr;

  if(!(ptr = malloc(size)))
    abort();

  return ptr;
}

_Noreturn void
__cxa_throw(void* exception, void* type, void (*destructor)(void*)) {
  fputs("qjs-sound: C++ exception thrown, aborting\n", stderr);
  abort();
}
