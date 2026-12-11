// vim: filetype=arduino
#ifndef _SOUND_H_
#define _SOUND_H_

#include <Arduino.h>
#include "pitches.h"

enum {
  BUZZER_PIN = 4,
};

struct sound_player {
  const uint16_t *notes;
  const uint16_t *durations;
  uint8_t len;
  uint8_t index;
  uint32_t note_start;
  bool is_playing;
};

static struct sound_player sfx = {0};

const uint16_t GAMEOVER_NOTES[] = { NOTE_A4, NOTE_G4, NOTE_F4, NOTE_C4 };
const uint16_t GAMEOVER_DURATIONS[] = { 120, 120, 120, 350 };

const uint16_t START_NOTES[] = { NOTE_C5, NOTE_E5, NOTE_G5 };
const uint16_t START_DURATIONS[] = { 80, 80, 150 };

static inline void play_melody(const uint16_t *notes, const uint16_t *durations, uint8_t len) {
  if (len == 0)
    return;

  // Queue melody
  sfx.notes = notes;
  sfx.durations = durations;
  sfx.len = len;
  sfx.index = 0;
  sfx.note_start = millis();
  sfx.is_playing = true;
  tone(BUZZER_PIN, sfx.notes[0], sfx.durations[0]); // Just start playing right-away
}

static inline void update_sound() {
  if (!sfx.is_playing)
    return;

  uint32_t current_time = millis();
  // Add some gap between notes so they don't overlap
  if (current_time - sfx.note_start >= (uint32_t)sfx.durations[sfx.index] + 20) {
    sfx.index += 1;

    if (sfx.index >= sfx.len) {
      sfx.is_playing = false;
      noTone(BUZZER_PIN);
    } else {
      sfx.note_start = current_time;
      tone(BUZZER_PIN, sfx.notes[sfx.index], sfx.durations[sfx.index]);
    }
  }
}

#endif
