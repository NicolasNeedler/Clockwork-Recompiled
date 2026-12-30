#pragma once
#include <stdint.h>
// One video field at 60.0988 Hz. Carry fractional stereo frames forward.
enum { CT_RATE_X10000 = 600988, CT_AUDIO_HZ = 48000 };
static inline int ct_audio_frames(uint32_t *carry) {
    uint32_t units = *carry + CT_AUDIO_HZ * 10000u;
    *carry = units % CT_RATE_X10000;
    return (int)(units / CT_RATE_X10000);
}
