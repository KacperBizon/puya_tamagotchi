#ifndef ART_H
#define ART_H

/* The launcher's order. The games come first. */
enum { APP_SNAKE, APP_TETRIS, APP_SHADOW, APP_GALLERY, APP_SETTINGS, APP_COUNT };

void art_title(void);
void art_menu(unsigned app, unsigned phase);
void art_result(const char *title, const char *label, unsigned value, unsigned best);

#endif
