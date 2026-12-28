/* sndobj-fixes: PluckFixed, a Pluck that can be plucked again.
 *
 * The binding constructs it instead of Pluck; it fills the delay line with
 * noise itself, on construction, rePluck() and setAmp().
 */
#ifndef SNDOBJ_FIXES_HPP
#define SNDOBJ_FIXES_HPP

#include <cstdlib>

#include "Pluck.h"

/* fills the delay line with sample-and-hold noise of amp * 10000 / maxscale
 * Hz, the rate Pluck gives its own noise source */
struct PluckFixed : Pluck {
  float scale_;

  PluckFixed(float fr, float amp, SndObj* inFr, float decay, float maxscale, int vecsize, float sr)
      : Pluck(fr, amp, inFr, decay, maxscale, vecsize, sr), scale_(maxscale) {
    Fill();
  }

  void
  Fill() {
    float freq = m_amp * 10000.f / scale_, v = 0;
    long period;

    if((period = (long)(freq > .1f ? m_sr / freq : m_sr / .1f)) < 1)
      period = 1;

    for(long n = 0; n < m_size; n++) {
      if(n % period == 0)
        v = m_amp * (2.f * (float)rand() / (float)RAND_MAX - 1.f);

      PutSample(v);
    }

    m_wpointer = 0;
  }

  void
  RePluck() {
    Disable();
    Fill();
    Enable();
  }

  void
  SetAmp(float amp, float maxscale) {
    scale_ = maxscale;
    Pluck::SetAmp(amp, maxscale);
    Fill();
  }
};

#endif
