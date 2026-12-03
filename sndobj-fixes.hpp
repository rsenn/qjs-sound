/* sndobj-fixes: subclasses of SndObj classes whose upstream code is wrong,
 * each replacing only the broken part. The binding constructs these instead
 * of the library classes; see BUGS for the defects they work around.
 *
 *   PluckFixed    noise source of Pluck (Randh never produces output)
 *   HilbFixed     imag output (summed with real instead of replacing it)
 *   BalanceFixed  zeroed delays, no 0 * HUGE_VAL at start up
 *   ButtFixed<B>  ButtBP/ButtBR/ButtHP/ButtLP difference equation
 */
#ifndef SNDOBJ_FIXES_HPP
#define SNDOBJ_FIXES_HPP

#include <cstdlib>

#include "Pluck.h"
#include "Hilb.h"
#include "Balance.h"
#include "ButtBP.h"

/* Pluck fills its delay line from a Randh, whose sample counter never
 * advances, so the string starts silent. This fills it with sample-and-hold
 * noise of the same rate (amp * 10000 / maxscale Hz). */
struct PluckFixed : Pluck {
  float scale_;

  PluckFixed(float fr, float amp, SndObj* inFr, float decay, float maxscale, int vecsize, float sr)
      : Pluck(fr, amp, inFr, decay, maxscale, vecsize, sr), scale_(maxscale) {
    Fill();
  }

  void
  Fill() {
    float freq = m_amp * 10000.f / scale_, v = 0;
    long period = (long)(freq > .1f ? m_sr / freq : m_sr / .1f);

    if(period < 1)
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

/* Hilb::DoProcess adds the second allpass chain onto the first one's output
 * (`m_output[i] += sig`), so imag = real + quadrature instead of the
 * quadrature alone. */
struct HilbFixed : Hilb {
  using Hilb::Hilb;

  short
  DoProcess() override {
    if(m_error)
      return 0;

    if(!m_input) {
      m_error = 3;
      return 0;
    }

    for(int pass = 0; pass < 2; pass++) {
      for(m_vecpos = 0; m_vecpos < m_vecsize; m_vecpos++) {
        double sig = 0;

        if(m_enable) {
          sig = (double)m_input->Output(m_vecpos);

          for(int i = pass * 6, j = i * 2; i < pass * 6 + 6; i++, j = i * 2)
            sig = allpass(sig, &m_delay[j], m_coef[i]);
        }

        m_output[m_vecpos] = (float)sig;
      }

      (pass ? imag : real)->DoProcess();
    }

    return 1;
  }
};

/* Balance leaves m_delay[3] and m_delay2[0] uninitialised, and divides by a
 * zero power at the start of a signal (0 * HUGE_VAL = NaN, which a following
 * recursive filter keeps forever). The gain is 0 while the input power is 0. */
struct BalanceFixed : Balance {
  BalanceFixed(SndObj* in1, SndObj* in2, float fr, int vecsize, float sr) : Balance(in1, in2, fr, vecsize, sr) {
    for(int i = 0; i < 4; i++)
      m_delay[i] = m_delay2[i] = 0.;
  }

  short
  DoProcess() override {
    if(m_error)
      return 0;

    if(!m_input || !m_comp) {
      m_error = 11;
      return 0;
    }

    for(m_vecpos = 0; m_vecpos < m_vecsize; m_vecpos++) {
      if(m_enable) {
        m_pow2 = filter(rectify(m_input->Output(m_vecpos)), m_delay);
        m_pow1 = filter(rectify(m_comp->Output(m_vecpos)), m_delay2);
        m_pow = m_pow2 > 0 ? m_pow1 / m_pow2 : 0;
        m_output[m_vecpos] = (float)(m_input->Output(m_vecpos) * m_pow);
      } else
        m_output[m_vecpos] = 0.f;
    }

    return 1;
  }
};

/* ButtBP::DoProcess multiplies the input by a0 and then uses a1/a2 that
 * already include a0, which is not the Butterworth filter whatever the type
 * (LP, HP, BP, BR). The direct form II below uses the coefficients as
 * SetParam() computes them: w = x - b1*w1 - b2*w2; y = a*w + a1*w1 + a2*w2. */
template <class B> struct ButtFixed : B {
  using B::B;

  short
  DoProcess() override {
    if(this->m_error)
      return 0;

    if(!this->m_input) {
      this->m_error = 11;
      return 0;
    }

    for(this->m_vecpos = 0; this->m_vecpos < this->m_vecsize; this->m_vecpos++) {
      if(this->m_enable) {
        if(this->m_inputfr || this->m_inputbw) {
          float fr = this->m_fr + (this->m_inputfr ? this->m_inputfr->Output(this->m_vecpos) : 0);
          float bw = this->m_bw + (this->m_inputbw ? this->m_inputbw->Output(this->m_vecpos) : 0);

          this->SetParam(fr, bw, this->m_type);
        }

        double w = this->m_input->Output(this->m_vecpos) - this->m_b1 * this->m_delay[0] - this->m_b2 * this->m_delay[1];

        this->m_output[this->m_vecpos] = (float)(this->m_a * w + this->m_a1 * this->m_delay[0] + this->m_a2 * this->m_delay[1]);
        this->m_delay[1] = this->m_delay[0];
        this->m_delay[0] = w;
      } else
        this->m_output[this->m_vecpos] = 0.f;
    }

    return 1;
  }
};

#endif
