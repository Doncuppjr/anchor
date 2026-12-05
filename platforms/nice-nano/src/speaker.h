#ifndef CUE_SPEAKER_H
#define CUE_SPEAKER_H

#include <stdbool.h>
#include <stdint.h>
#include "cue_adpcm.h"

int speaker_start(void);
bool speaker_is_ready(void);
void speaker_enable(bool enabled);
void speaker_reset(void);
void speaker_queue(const int16_t samples[CUE_SAMPLES], uint16_t sequence);
void speaker_queue_stereo(const int16_t *samples, unsigned input_frames, uint16_t sequence);
void speaker_report(void);
void speaker_trace(uint16_t sequence, uint32_t started_us);

#endif
