#include <Wire.h>
#include "lcd.h"
#include "pitches.h"
#include "sound.h"

enum {
  LCD_WIDTH = 16,
  LCD_HEIGHT = 2,

  INITIAL_MOVE_DELAY = 500, // 0.5s
  MIN_MOVE_DELAY = 60,      // 0.06s
  GAMEOVER_DELAY = 1000,    // 1s before displaying gameover screen
  SPEED_STEP_MS = 4,        // Descrease delay by 4ms for each point

  ROCK_CHAR = '*',
  CAR_CHAR = '>',
  CRASH_CHAR = '#',

  ROCK_COUNT = 3,
  ROCK_INACTIVE = 0xff,

  MOVE_UP_BTN_PIN = 2,
  MOVE_DOWN_BTN_PIN = 3,
};

struct gamestate {
  bool running;

  char screen[LCD_WIDTH * LCD_HEIGHT]; // LCD is 16 columns by 2 lines
  uint8_t rocks[ROCK_COUNT];           // bit 0: Y-axis, bits[1:4]: X-axis
  uint8_t car_y;                       // 0 or 1, 0: first line, 1: second line
  uint16_t score;

  int last_move_up;
  int last_move_down;
};

static struct gamestate state;
static uint32_t last_move_time = 0;
static uint32_t last_spawn_time = 0;

void setup() {
  Serial.begin(115200);
  Wire.begin();
  delay(50);

  // Leave A0 disconnected to generate random noise
  randomSeed(analogRead(A0));

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(MOVE_UP_BTN_PIN, INPUT_PULLUP);
  pinMode(MOVE_DOWN_BTN_PIN, INPUT_PULLUP);

  lcd_setup();
  memset(&state, 0, sizeof(struct gamestate));
  memset(&state.rocks[0], 0xff, ROCK_COUNT * sizeof(uint8_t));
  state.running = true;
  state.last_move_up = HIGH;
  state.last_move_down = HIGH;

  spawn_rocks(&state);
  update_screen(&state);
  play_melody(START_NOTES, START_DURATIONS, 3);
}

void loop() {
  update_sound();

  if (!state.running)
    return; // Stop GAME!

  // Force update screen if car moves
  if (update_inputs(&state)) {
    if (check_collision(&state)) {
      game_over(&state);
      return;
    }

    update_screen(&state);
  }

  uint32_t move_delay = get_move_delay(state.score);
  uint32_t spawn_delay = move_delay * 6; // Always 6 tile always
  uint32_t current_time = millis();

  if (current_time - last_spawn_time >= spawn_delay) {
    last_spawn_time = current_time;
    spawn_rocks(&state);
  }

  if (current_time - last_move_time >= move_delay) {
    last_move_time = current_time;

    move_rocks(&state);
    if (check_collision(&state)) {
      game_over(&state);
      return;
    }

    update_screen(&state);
  }
}

static uint32_t get_move_delay(uint32_t score) {
  uint32_t reduction = score * SPEED_STEP_MS;
  if (reduction >= (INITIAL_MOVE_DELAY - MIN_MOVE_DELAY))
    return MIN_MOVE_DELAY; // Cap speed
  return INITIAL_MOVE_DELAY - reduction;
}

static bool update_inputs(struct gamestate *state) {
  int current_up = digitalRead(MOVE_UP_BTN_PIN);
  int current_down = digitalRead(MOVE_DOWN_BTN_PIN);

  bool screen_dirty = false;

  if (state->last_move_up == HIGH && current_up == LOW && state->car_y != 0) {
    state->car_y = 0;
    screen_dirty = true;

    if (!sfx.is_playing)
      tone(BUZZER_PIN, NOTE_E5, 35); // E5 for 35ms
  }
  if (state->last_move_down == HIGH && current_down == LOW && state->car_y != 1) {
    state->car_y = 1;
    screen_dirty = true;

    if (!sfx.is_playing)
      tone(BUZZER_PIN, NOTE_A4, 35); // A4 for 35ms
  }

  state->last_move_up = current_up;
  state->last_move_down = current_down;
  return screen_dirty;
}

static void spawn_rocks(struct gamestate *state) {
  for (int i = 0; i < ROCK_COUNT; i += 1) {
    if (state->rocks[i] != ROCK_INACTIVE)
      continue; // Skip active rocks

    // Spawn at rightmost column (15) on random row (0 or 1)
    state->rocks[i] = ((LCD_WIDTH - 1) << 1) | random(2);
    break; // Spawn only one rock per interval
  }
}

static void move_rocks(struct gamestate *state) {
  for (int i = 0; i < ROCK_COUNT; i += 1) {
    if (state->rocks[i] == ROCK_INACTIVE)
      continue;

    uint8_t rock_x = state->rocks[i] >> 1;
    uint8_t rock_y = state->rocks[i] & 1;

    if (rock_x == 0) {
      state->rocks[i] = ROCK_INACTIVE; // Reached left edge, go offscreen
      state->score += 1;               // Succeffully missed rock, here's one point
      if (!sfx.is_playing)
        tone(BUZZER_PIN, NOTE_A5, 45); // A5 for 45ms
    } else {
      rock_x -= 1;
      state->rocks[i] = (rock_x << 1) | rock_y;
    }
  }
}

static void update_screen(struct gamestate *state) {
  memset(state->screen, ' ', LCD_WIDTH * LCD_HEIGHT * sizeof(char));

  for (int i = 0; i < ROCK_COUNT; i += 1) {
    if (state->rocks[i] == ROCK_INACTIVE)
      continue; // Ignore offscreen

    uint8_t rock_x = state->rocks[i] >> 1;
    uint8_t rock_y = state->rocks[i] & 1;
    uint8_t index = rock_x + (rock_y * LCD_WIDTH);
    state->screen[index] = ROCK_CHAR;
  }

  // Draw car at column 0
  state->screen[state->car_y * LCD_WIDTH] = CAR_CHAR;

  lcd_nprint(&state->screen[0], 0, 0, LCD_WIDTH);
  lcd_nprint(&state->screen[LCD_WIDTH], 1, 0, LCD_WIDTH);
}

static bool check_collision(const struct gamestate *state) {
  for (int i = 0; i < ROCK_COUNT; i += 1) {
    if (state->rocks[i] == ROCK_INACTIVE)
      continue; // Ignore any offscreen

    uint8_t rock_x = state->rocks[i] >> 1;
    uint8_t rock_y = state->rocks[i] & 1;

    // Just check if rock is in the same character as the car
    if (rock_x == 0 && rock_y == state->car_y) {
      return true;
    }
  }

  return false;
}

static void game_over(gamestate *state) {
  state->running = false;

  // Draw crash spot and wait a lil'
  state->screen[state->car_y * LCD_WIDTH] = CRASH_CHAR;
  lcd_nprint(&state->screen[0], 0, 0, LCD_WIDTH);
  lcd_nprint(&state->screen[LCD_WIDTH], 1, 0, LCD_WIDTH);
  delay(GAMEOVER_DELAY);
  play_melody(GAMEOVER_NOTES, GAMEOVER_DURATIONS, 4);

  lcd_clear();
  lcd_print("   GAME OVER!   ", 0, 0);

  char buf[LCD_WIDTH + 1] = {0};
  int len = snprintf(buf, LCD_WIDTH, "Score: %u", state->score);
  lcd_nprint(buf, 1, 0, len);
}
