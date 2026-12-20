#include "games.h"
#include "board.h"
#include "feedback.h"
#include "gfx.h"
#include "save.h"
#include "drivers/oled.h"

typedef struct { uint8_t first, count; } GalleryImage;    /* frames */
typedef struct { uint16_t ms, pages; } GalleryFrame;      /* pages: index of the first of 16 */
#include "assets/gallery.h"

enum { IMAGES = sizeof gallery_images / sizeof gallery_images[0] };
static unsigned image, frame;
static uint32_t shown_at;

void gallery_show(unsigned index, uint32_t now)
{
    /* Also covers a saved title picture that is gone after the gallery was rebuilt. */
    image = index < IMAGES ? index : 0;
    frame = 0;
    shown_at = now;
}

int gallery_tick(uint32_t now)
{
    const GalleryImage *g = &gallery_images[image];
    if (g->count < 2 || now - shown_at < gallery_frames[g->first + frame].ms) return 0;
    if (++frame == g->count) frame = 0;
    shown_at = now;
    return 1;
}

static GameUpdate browse(int forward, uint32_t now)
{
    gallery_show(forward ? image + 1 : image ? image - 1 : IMAGES - 1, now);
    feedback(CUE_MOVE, now);
    return GAME_REDRAW;
}

GameUpdate gallery_update(uint8_t keys, uint32_t now)
{
    if (keys & KEY_UP) return GAME_SLEEP;
    if (IMAGES > 1 && (keys & (KEY_LEFT | KEY_RIGHT))) return browse(keys & KEY_RIGHT, now);
    if (keys) return GAME_MENU;
    return gallery_tick(now) ? GAME_REDRAW : GAME_IDLE;
}

static const uint8_t *page_data(unsigned page)
{
    return gallery_data + gallery_pages[gallery_frames[gallery_images[image].first + frame].pages + page];
}

void gallery_draw(unsigned page)
{
    gfx_packed(page_data(page));
}

void gallery_draw_half(void)
{
    for (unsigned page = 0; page < OLED_PAGES; ++page)
        gfx_packed_half(32, 24 + 4 * (int)page, page_data(page));
}

/* Settings: a list of two items, the first of which opens the picture picker. */
static uint8_t picking, sound_selected;

void settings_start(void)
{
    picking = sound_selected = 0;
}

GameUpdate settings_update(uint8_t keys, uint32_t now)
{
    if (!keys) return picking && gallery_tick(now) ? GAME_REDRAW : GAME_IDLE;
    if (picking) {
        if (keys & KEY_RIGHT) {
            if (save.cover == image) return GAME_IDLE;
            save.cover = image;
            feedback(CUE_GOOD, now);
            return GAME_SAVE;
        }
        if (!(keys & KEY_LEFT)) return browse(keys & KEY_DOWN, now);
        picking = 0;
    } else if (keys & KEY_LEFT) {
        return GAME_MENU;
    } else if (!(keys & KEY_RIGHT)) {
        sound_selected ^= 1;
    } else if (sound_selected) {
        save.muted ^= 1;
        feedback(CUE_GOOD, now);   /* heard only when the sound was switched on */
        return GAME_SAVE;
    } else {
        picking = 1;
        gallery_show(save.cover, now);
    }
    feedback(CUE_MOVE, now);
    return GAME_REDRAW;
}

void settings_draw(void)
{
    if (!picking) {
        gfx_center(4, "SETTINGS", 2);
        gfx_text(14, 42, "TITLE PICTURE", 1);
        gfx_text(14, 70, "SOUND", 1);
        gfx_text(92, 70, save.muted ? "OFF" : "ON", 1);
        gfx_box(1, sound_selected ? 62 : 34, 126, 23);
        gfx_center(105, sound_selected ? "RIGHT ON/OFF" : "RIGHT OPEN", 1);
        gfx_center(117, "LEFT FOR MENU", 1);
        return;
    }
    gfx_center(6, "TITLE PICTURE", 1);
    gallery_draw_half();
    gfx_number(4, 94, image + 1);
    gfx_text(19, 94, "OF", 1);
    gfx_number(34, 94, IMAGES);
    if (image == save.cover) gfx_text(89, 94, "IN USE", 1);
    gfx_center(107, "UP/DOWN CHANGE", 1);
    gfx_center(118, "RIGHT SET  LEFT BACK", 1);
}
