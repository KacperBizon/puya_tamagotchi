#include "save.h"
#include "drivers/py32.h"

enum { PAGES = 4, WORDS = 32, SLOTS = 4 };
typedef struct { uint32_t page[PAGES][WORDS]; } Slot;
#ifdef __arm__
static const volatile Slot *const slots = (const volatile Slot *)0x08005800;
#else
static Slot slots[SLOTS];
static unsigned broken_slots;   /* host tests: bit n makes writes to slot n fail */
#endif
static Slot pending;
static unsigned latest = SLOTS-1;
static unsigned failed;         /* slots that failed a write since boot: worn pages fail again */
static uint32_t sequence;
Save save;
_Static_assert(sizeof save <= 384, "Save payload exceeds three pages");

static uint32_t checksum(const volatile Slot *slot)
{
    uint32_t crc = ~0u;
    for (unsigned page = 0; page < PAGES; ++page) {
        unsigned count = page == 3 ? 2 : WORDS;
        for (unsigned i = 0; i < count; ++i) {
            crc ^= slot->page[page][i];
            for (unsigned bit = 0; bit < 32; ++bit)
                crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
        }
    }
    return ~crc;
}

int save_load(void)
{
    int found = 0;
    for (unsigned i = 0; i < SLOTS; ++i) {
        const volatile Slot *s = slots+i;
        uint32_t seq = s->page[3][1];
        if (s->page[3][0] != SAVE_MAGIC || s->page[3][2] != checksum(s)) continue;
        if (found && (int32_t)(seq-sequence) <= 0) continue;
        sequence = seq;
        latest = i;
        found = 1;
    }
    if (found) copy_bytes(&save, (const void *)&slots[latest], sizeof save);
    return found;
}

#ifdef __arm__
#define FLASH_REG(offset) REG32(0x40022000u + (offset))
#define CONTROL FLASH_REG(0x14)
#define STATUS FLASH_REG(0x10)
static void timings(void)
{
    volatile const uint32_t *t = (const uint32_t *)0x1fff011c;
    FLASH_REG(0x100) = t[0] & 511;
    FLASH_REG(0x104) = (t[0] >> 18) & 1023;
    FLASH_REG(0x108) = t[1] & 511;
    FLASH_REG(0x10c) = (t[1] >> 16) & 4095;
    FLASH_REG(0x110) = (t[0] >> 9) & 511;
    FLASH_REG(0x114) = t[2] & 0x3ffff;
    FLASH_REG(0x118) = t[3] & 0x3ffff;
    FLASH_REG(0x11c) = t[4] & 65535;
    FLASH_REG(0x120) = (t[4] >> 16) & 0x3fff;
}

static int ready(void)
{
    unsigned timeout = 1000000;
    while ((STATUS & (1u<<16)) && --timeout) {}
    return timeout && !(STATUS & 0x8010);
}

static int write_page(unsigned slot, unsigned page)
{
    volatile uint32_t *dst = (volatile uint32_t *)slots[slot].page[page];
    STATUS = 0x8011;
    CONTROL |= 2;
    dst[0] = 0xff;
    int ok = ready();
    CONTROL &= ~2u;
    if (!ok) return 0;
    CONTROL |= 1;
    uint32_t irq = irq_save();
    for (unsigned i = 0; i < WORDS; ++i) {
        if (i == WORDS-1) CONTROL |= 1u<<19;
        dst[i] = pending.page[page][i];
    }
    irq_restore(irq);
    ok = ready();
    CONTROL &= ~1u;
    for (unsigned i = 0; i < WORDS; ++i)
        if (dst[i] != pending.page[page][i]) return 0;
    return ok;
}
#endif

int save_commit(void)
{
    unsigned next = latest;
    for (unsigned i = 1; next == latest && i < SLOTS; ++i)
        if (!(failed & (1u << ((latest+i) % SLOTS)))) next = (latest+i) % SLOTS;
    if (next == latest) {
        /* Every other slot has failed: try them again in turn, never overwriting the newest save. */
        failed = 0;
        next = (latest+1) % SLOTS;
    }
    copy_bytes(&pending, &save, sizeof save);
    pending.page[3][0] = SAVE_MAGIC;
    /* Use up the number even if the write fails, so a retry always outranks a half-written slot. */
    pending.page[3][1] = ++sequence;
    pending.page[3][2] = checksum(&pending);
    int ok = 1;
#ifdef __arm__
    if (CONTROL & (1u<<31)) {
        FLASH_REG(8) = 0x45670123;
        FLASH_REG(8) = 0xcdef89ab;
    }
    if (CONTROL & (1u<<31)) return 0;
    timings();
    for (unsigned p = 0; ok && p < PAGES; ++p) ok = write_page(next,p);
    CONTROL |= 1u<<31;
#else
    if (broken_slots & (1u << next)) {
        for (unsigned w = 0; w < WORDS; ++w) slots[next].page[0][w] = ~0u;   /* erased, then failed */
        ok = 0;
    } else {
        slots[next] = pending;
    }
#endif
    if (!ok) {
        failed |= 1u << next;
        return 0;
    }
    latest = next;
    return 1;
}
