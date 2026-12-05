#include <assert.h>
#include <string.h>
#include "../save.c"

int main(void)
{
    assert(!save_load());
    Save old, fresh;
    memset(&old, 0x31, sizeof old);
    memset(&fresh, 0x72, sizeof fresh);
    save = old;
    for (unsigned i = 0; i < SLOTS; ++i) assert(save_commit());
    Slot original = slots[0];
    save = fresh;
    assert(save_commit());
    Slot replacement = slots[0];
    for (unsigned cut = 0; cut <= PAGES * (WORDS+1); ++cut) {
        slots[0] = original;
        unsigned step = 0;
        for (unsigned p = 0; p < PAGES; ++p) {
            if (step++ < cut) memset(slots[0].page[p], 0xff, 128);
            for (unsigned w = 0; w < WORDS; ++w)
                if (step++ < cut) slots[0].page[p][w] = replacement.page[p][w];
        }
        assert(save_load());
        assert(!memcmp(&save, &old, sizeof save) || !memcmp(&save, &fresh, sizeof save));
    }
    assert(!memcmp(&save, &fresh, sizeof save));
    slots[0].page[1][10] ^= 1;
    assert(save_load() && !memcmp(&save, &old, sizeof save));
}
