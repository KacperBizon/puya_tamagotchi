#undef NDEBUG   /* the checks call the code under test inside assert() */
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
    for (unsigned cut = 0; cut <= PAGES * (PAGE_WORDS+1); ++cut) {
        slots[0] = original;
        unsigned step = 0;
        for (unsigned p = 0; p < PAGES; ++p) {
            uint32_t *page = &slots[0].word[p * PAGE_WORDS];
            if (step++ < cut) memset(page, 0xff, 128);
            for (unsigned w = 0; w < PAGE_WORDS; ++w)
                if (step++ < cut) page[w] = replacement.word[p * PAGE_WORDS + w];
        }
        assert(save_load());
        assert(!memcmp(&save, &old, sizeof save) || !memcmp(&save, &fresh, sizeof save));
    }
    assert(!memcmp(&save, &fresh, sizeof save));
    slots[0].word[30] ^= 1;
    assert(save_load() && !memcmp(&save, &old, sizeof save));

    /* A slot that fails to write is skipped from then on, while another slot is left. */
    save = fresh;
    unsigned worn = (latest + 1) % SLOTS;
    broken_slots = 1u << worn;
    assert(!save_commit());
    for (unsigned i = 0; i < 3 * SLOTS; ++i) assert(save_commit() && latest != worn);
    broken_slots = 0;
    assert(save_load() && !memcmp(&save, &fresh, sizeof save));

    /* Even with every other slot failing, retries never overwrite the newest save. */
    unsigned newest = latest;
    broken_slots = ((1u << SLOTS) - 1) & ~(1u << newest);
    save = old;
    for (unsigned i = 0; i < 2 * SLOTS; ++i) assert(!save_commit());
    broken_slots = 0;
    assert(save_load() && latest == newest && !memcmp(&save, &fresh, sizeof save));
    save = old;
    assert(save_commit());
    assert(save_load() && !memcmp(&save, &old, sizeof save));
}
