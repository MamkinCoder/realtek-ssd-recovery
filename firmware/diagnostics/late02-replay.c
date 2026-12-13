#include "late02.h"

typedef struct {
    volatile Word cursor, count, pending, kind, bank, run;
    volatile uint8_t slots[8][16];
    volatile Word ring[256];
} Fixture;

extern Fixture fixture;
extern Word stockWait(volatile Word *, Word);
extern volatile Record reports[8];

_Static_assert(sizeof(Record)==116,"report format");

static Word transaction(Word bank, Word kind, volatile Receipt *r) {
    r->queued_before=fixture.count;
    r->before=fixture.cursor;
    if (r->queued_before || fixture.pending) return 1;
    fixture.bank=bank;
    fixture.kind=kind;
    fixture.pending=1;
    r->wait=stockWait(&r->word,bank);
    r->after=fixture.cursor;
    r->queued_after=fixture.count;
    if (r->word==(bank<<16|1) && ((r->after-r->before)&511)==2)
        r->detail=fixture.ring[(r->before+1)&255]&255;
    return 0;
}

static Word read02(Word bank, Word addr, volatile uint8_t *slot, volatile Receipt *r) {
    if (slot!=fixture.slots[bank] || addr!=2) return 1;
    return transaction(bank,2,r);
}

static Word calibrate(Word bank, volatile Receipt *r) {
    return transaction(bank,249,r);
}

Word replay(void) {
    for (Word b=0;b<8;b++) {
        Word result=measure02(&reports[b],fixture.run,b,7,fixture.slots[b],read02,calibrate);
        if (result) return 256*b+result;
    }
    return 0;
}
