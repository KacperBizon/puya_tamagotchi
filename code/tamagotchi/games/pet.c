#include "games.h"
#include "art.h"
#include "board.h"
#include "feedback.h"
#include "gfx.h"

enum Stage { NEW, EGG, LARVA, BUTTERFLY, LOST };
enum { MAX_NEED = 8, TICK_MS = 7200000 };

static struct {
    enum Stage stage;
    uint8_t food, joy, energy, asleep, care, age, neglected;
    uint8_t dark, light_known;
    uint32_t last_tick, light_at, message_at;
    const char *message;
} pet;

static void new_egg(uint32_t now)
{
    pet.stage = EGG;
    pet.food = pet.joy = pet.energy = 6;
    pet.age = pet.care = pet.neglected = pet.asleep = 0;
    pet.last_tick = now;
    pet.message = 0;
}

void pet_enter(uint32_t now)
{
    if (pet.stage == NEW) new_egg(now);
    pet.light_at = now - 2000u;
}

static uint8_t increase(uint8_t value, unsigned by)
{
    unsigned result = value + by;
    return result < MAX_NEED ? result : MAX_NEED;
}

static void grow(void)
{
    pet.stage = pet.stage == EGG ? LARVA : BUTTERFLY;
    pet.age = 0;
}

int pet_tick(uint32_t now, int visible)
{
    if (pet.stage == NEW || pet.stage == LOST) return 0;
    int changed = 0;
    if ((visible && now - pet.light_at >= 2000u) ||
        (pet.asleep && now - pet.last_tick >= TICK_MS)) {
        uint16_t sample;
        pet.light_at = now;
        uint8_t known = board_light(&sample);
        uint8_t dark = known && (sample < (pet.dark ? 1450 : 1050));
        changed = known != pet.light_known || dark != pet.dark;
        pet.light_known = known;
        pet.dark = dark;
    }
    if (pet.message && now - pet.message_at >= 1600u) {
        pet.message = 0;
        changed = 1;
    }
    uint32_t interval = pet.stage == EGG ? 30000u : TICK_MS;
    if (now - pet.last_tick < interval) return changed;
    pet.last_tick += interval;
    if (pet.stage == EGG) {
        grow();
        return 1;
    }
    if (pet.age < 255) ++pet.age;
    if (pet.food) --pet.food;
    if (pet.asleep) {
        pet.energy = increase(pet.energy, pet.dark ? 3 : 2);
        if (pet.energy == MAX_NEED) pet.asleep = 0;
    } else {
        if (pet.joy) --pet.joy;
        if (pet.energy) --pet.energy;
    }
    if (!pet.food && !pet.joy) {
        if (++pet.neglected >= 3) pet.stage = LOST;
    } else {
        pet.neglected = 0;
    }
    if (pet.stage == LARVA && pet.age >= 6 && pet.care >= 3) grow();
    return 1;
}

GameUpdate pet_input(uint8_t pressed, uint32_t now)
{
    if (pressed & KEY_LEFT) return GAME_MENU;
    if (pet.stage == LOST) {
        if (!(pressed & KEY_UP)) return GAME_IDLE;
        new_egg(now);
        return GAME_REDRAW;
    }
    if (pet.stage == EGG) {
        if (!(pressed & KEY_UP)) return GAME_IDLE;
        grow();
        feedback(CUE_GROW, now);
        return GAME_REDRAW;
    }
    if (!(pressed & (KEY_UP | KEY_DOWN | KEY_RIGHT))) return GAME_IDLE;
    enum Cue cue = CUE_GOOD;
    if (pressed & KEY_DOWN) {
        pet.asleep = !pet.asleep;
        pet.message = pet.asleep ? "GOOD NIGHT" : "WIDE AWAKE";
    } else if (pet.asleep) {
        pet.message = "DOWN TO WAKE";
        cue = CUE_MOVE;
    } else if (pressed & KEY_UP) {
        if (pet.food < MAX_NEED && pet.care < 255) ++pet.care;
        pet.food = increase(pet.food, 3);
        pet.message = "MUNCH MUNCH";
    } else if (pet.energy) {
        --pet.energy;
        if (pet.care < 255) ++pet.care;
        pet.joy = increase(pet.joy, 3);
        pet.message = "HAPPY DANCE";
    } else {
        pet.message = "TIME FOR A NAP";
        cue = CUE_MOVE;
    }
    pet.message_at = now;
    feedback(cue, now);
    return GAME_REDRAW;
}

static void meter(int y, const char *label, unsigned value)
{
    gfx_text(6, y, label, 1);
    for (unsigned i = 0; i < MAX_NEED; ++i) {
        int x = 54 + (int)i * 9;
        if (i < value) gfx_fill(x, y + 1, 7, 5);
        else gfx_box(x, y + 1, 7, 5);
    }
}

void pet_draw(unsigned phase)
{
    static const char *const stages[] = {"", "EGG", "CATERPILLAR", "BUTTERFLY"};
    if (pet.stage == LOST) {
        gfx_center(18, "EMPTY NEST", 2);
        art_egg(64, 46, phase);
        gfx_center(91, "UP FOR A NEW EGG", 1);
        gfx_center(111, "LEFT FOR MENU", 1);
        return;
    }
    gfx_text(3, 3, stages[pet.stage], 1);
    if (pet.light_known) gfx_text(95, 3, pet.dark ? "NIGHT" : "DAY", 1);
    gfx_fill(0, 13, 128, 1);
    if (pet.stage == EGG) art_egg(64, 28, phase);
    else if (pet.stage == LARVA) art_larva(64, 39, pet.asleep ? 0 : phase);
    else art_butterfly(64, 16, pet.asleep ? 2 : phase, 0);
    if (pet.asleep) gfx_text(97, 27, "ZZ", 1);
    const char *status = pet.message;
    if (!status) {
        if (pet.stage == EGG) status = "READY TO HATCH";
        else if (pet.asleep) status = "SLEEPING";
        else if (pet.food <= 2) status = "HUNGRY";
        else if (pet.energy <= 2) status = "SLEEPY";
        else if (pet.joy <= 2) status = "LONELY";
        else status = "CONTENT";
    }
    gfx_center(61, status, 1);
    meter(72, "FOOD", pet.food);
    meter(83, "JOY", pet.joy);
    meter(94, "ENERGY", pet.energy);
    gfx_fill(0, 105, 128, 1);
    if (pet.stage == EGG) {
        gfx_center(113, "UP HATCH  LEFT MENU", 1);
    } else {
        gfx_center(109, "UP FEED  RIGHT PLAY", 1);
        gfx_center(119, pet.asleep ? "DOWN WAKE  LEFT MENU" : "DOWN NAP  LEFT MENU", 1);
    }
}

#include "save.h"
void pet_store(uint32_t now)
{
    save.pet[0] = pet.stage;
    save.pet[1] = pet.food;
    save.pet[2] = pet.joy;
    save.pet[3] = pet.energy;
    save.pet[4] = pet.asleep;
    save.pet[5] = pet.care;
    save.pet[6] = pet.age;
    save.pet[7] = pet.neglected;
    save.pet_elapsed = now - pet.last_tick;
}
void pet_restore(uint32_t now)
{
    if (save.pet[0] < EGG || save.pet[0] > LOST || save.pet[1] > MAX_NEED || save.pet[2] > MAX_NEED ||
        save.pet[3] > MAX_NEED || save.pet[4] > 1)
        return;
    pet.stage = save.pet[0];
    pet.food = save.pet[1];
    pet.joy = save.pet[2];
    pet.energy = save.pet[3];
    pet.asleep = save.pet[4];
    pet.care = save.pet[5];
    pet.age = save.pet[6];
    pet.neglected = save.pet[7];
    pet.last_tick = now - save.pet_elapsed;
}

unsigned pet_stage(void) { return pet.stage; }

uint32_t pet_next_update(uint32_t now)
{
    if (pet.stage == LOST) return UINT32_MAX;
    uint32_t interval = pet.stage == EGG ? 30000u : TICK_MS;
    uint32_t elapsed = now - pet.last_tick;
    return elapsed >= interval ? 0 : interval - elapsed;
}
