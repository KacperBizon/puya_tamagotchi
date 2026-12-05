#ifndef ART_H
#define ART_H

enum { APP_PET, APP_SNAKE, APP_TETRIS, APP_SHADOW, APP_COUNT };

void art_butterfly(int center_x, int y, unsigned phase, int small);
void art_egg(int center_x, int y, unsigned phase);
void art_larva(int center_x, int y, unsigned phase);
void art_meadow(int ground_y);
void art_title(unsigned phase);
void art_menu(unsigned app, unsigned phase);
void art_result(const char *title, const char *label, unsigned value);

#endif
