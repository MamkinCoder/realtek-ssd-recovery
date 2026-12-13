#include "late02-observer.h"

typedef struct {
    volatile Word cursor, count, pending, kind, bank, run;
    volatile uint8_t slots[8][16];
    volatile Word ring[256];
} Fixture;

extern Fixture fixture;
extern Word stockWait(volatile Word *, Word);
extern volatile Observation reports;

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

Word replay(void) {
    QueueState q={fixture.cursor,fixture.count,fixture.pending};
    if (beginObservation(&reports,fixture.run,q)) return 1;
    Word failed=0;
    for (Word b=0;b<8;b++) {
        q=(QueueState){fixture.cursor,fixture.count,fixture.pending};
        if (beforeF9(&reports,b,7,q,fixture.slots[b],read02)) return 256*b+2;
        Receipt original={0};
        if (transaction(b,249,&original)) return 256*b+3;
        failed |= original.wait | (original.word&0x3ffb);
        if (afterF9(&reports,b,&original)) return 256*b+3;
    }
    return failed?0xff02:0;
}
