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

GameUpdate settings_update(uint8_t keys, uint32_t now)
{
    if (keys & KEY_LEFT) return GAME_MENU;
    if (keys & KEY_RIGHT) {
        if (save.cover == image) return GAME_IDLE;
        save.cover = image;
        feedback(CUE_GOOD, now);
        return GAME_SAVE;
    }
    if (keys) return browse(keys & KEY_DOWN, now);
    return gallery_tick(now) ? GAME_REDRAW : GAME_IDLE;
}

void settings_draw(void)
{
    gfx_center(6, "TITLE PICTURE", 1);
    gallery_draw_half();
    gfx_number(4, 94, image + 1);
    gfx_text(19, 94, "OF", 1);
    gfx_number(34, 94, IMAGES);
    if (image == save.cover) gfx_text(89, 94, "IN USE", 1);
    gfx_center(107, "UP/DOWN CHANGE", 1);
    gfx_center(118, "RIGHT SET  LEFT MENU", 1);
}
