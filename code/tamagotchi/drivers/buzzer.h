/*
 * Passive buzzer on TIM1_CH2 (PB0), PWM square wave, with a tiny melody player.
 *
 * Writing music: a song is an array of {note, duration in ms} steps.
 *
 *     static const buzzer_step_t jingle[] = {
 *         NOTE(D4, 150), NOTE(A4, 150), NOTE(A3, 300), NOTE(D5, 450),
 *         NOTE(REST, 100),
 *         NOTE(FS4, 200),
 *     };
 *     buzzer_play_song(jingle);
 *
 * Note names: letter + octave, C3..B7. Sharps use S: CS4 = C#4 (= Db4), AS5 = A#5.
 * NOTE(REST, ms) is a pause. Equal temperament, A4 = 440 Hz.
 *
 * Playback is non-blocking and driven by buzzer_tick(), which must be called
 * once per millisecond (hook it to the SysTick, see timebase_set_tick_hook()).
 * Each note starts loud and fades out like a struck bell, with a short silent
 * gap at its end so repeated notes stay distinct.
 *
 * Pin muxing (PB0 = AF2 for TIM1_CH2) is board specific and done by the caller.
 */
#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>

/* Timer period of each note: the tick is 4 MHz (24 MHz / (PSC 5 + 1)), so 4 MHz / f - 1, rounded.
 * Equal temperament, A4 = 440 Hz. */
enum {
    NOTE_REST = 0,
    NOTE_C3 = 30577, NOTE_CS3 = 28861, NOTE_D3 = 27241, NOTE_DS3 = 25712, NOTE_E3 = 24269, NOTE_F3 = 22907,
    NOTE_FS3 = 21621, NOTE_G3 = 20407, NOTE_GS3 = 19262, NOTE_A3 = 18181, NOTE_AS3 = 17160, NOTE_B3 = 16197,
    NOTE_C4 = 15288, NOTE_CS4 = 14430, NOTE_D4 = 13620, NOTE_DS4 = 12855, NOTE_E4 = 12134, NOTE_F4 = 11453,
    NOTE_FS4 = 10810, NOTE_G4 = 10203, NOTE_GS4 = 9630, NOTE_A4 = 9090, NOTE_AS4 = 8580, NOTE_B4 = 8098,
    NOTE_C5 = 7644, NOTE_CS5 = 7214, NOTE_D5 = 6809, NOTE_DS5 = 6427, NOTE_E5 = 6066, NOTE_F5 = 5726,
    NOTE_FS5 = 5404, NOTE_G5 = 5101, NOTE_GS5 = 4815, NOTE_A5 = 4544, NOTE_AS5 = 4289, NOTE_B5 = 4049,
    NOTE_C6 = 3821, NOTE_CS6 = 3607, NOTE_D6 = 3404, NOTE_DS6 = 3213, NOTE_E6 = 3033, NOTE_F6 = 2862,
    NOTE_FS6 = 2702, NOTE_G6 = 2550, NOTE_GS6 = 2407, NOTE_A6 = 2272, NOTE_AS6 = 2144, NOTE_B6 = 2024,
    NOTE_C7 = 1910, NOTE_CS7 = 1803, NOTE_D7 = 1702, NOTE_DS7 = 1606, NOTE_E7 = 1516, NOTE_F7 = 1431,
    NOTE_FS7 = 1350, NOTE_G7 = 1275, NOTE_GS7 = 1203, NOTE_A7 = 1135, NOTE_AS7 = 1072, NOTE_B7 = 1011,
};

typedef struct {
    uint16_t note;          /* NOTE_* */
    uint16_t ms;            /* duration of this step */
} buzzer_step_t;

#define NOTE(n, duration_ms)  { NOTE_##n, (duration_ms) }

void buzzer_init(void);
void buzzer_play(const buzzer_step_t *song, unsigned steps);  /* starts at once, restarts if already playing */
void buzzer_stop(void);
int  buzzer_playing(void);
void buzzer_tick(void);                                       /* call every 1 ms */

#define buzzer_play_song(song)  buzzer_play((song), sizeof(song) / sizeof((song)[0]))

#endif
