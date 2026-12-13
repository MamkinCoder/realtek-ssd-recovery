#include "late02-observer.h"

extern void stockGet(Word, Word, Word, Word, Word);
extern void stockDelay(Word);
extern Word stockWait(volatile Word *, Word);
extern Word stockFull(Word, Word);
extern volatile Word cursor, queued, ringWords[256];
extern volatile uint8_t selector, driveBytes[8][16];
extern volatile uint16_t currentTag;
extern volatile Observation reports;

static QueueState snapshot(Word bank) {
    QueueState q;
    q.cursor=cursor&511;
    q.queued=queued&2047;
    q.pending=selector || currentTag!=bank || stockFull(bank,6);
    return q;
}

static Word readFeature02(Word bank, Word addr, volatile uint8_t *slot, volatile Receipt *r) {
    if (addr!=2 || bank>=8 || slot!=driveBytes[bank]) return 1;
    QueueState q=snapshot(bank);
    if (q.pending || q.queued) return 2;
    r->before=q.cursor;
    r->queued_before=q.queued;
    __sync_synchronize();
    stockGet(2,bank,2,(Word)(uintptr_t)slot&0x1fffffff,16);
    stockDelay(100);
    r->wait=stockWait(&r->word,bank);
    __sync_synchronize();
    r->after=cursor&511;
    r->queued_after=queued&2047;
    return selector || currentTag!=bank;
}

Word observeSetting(Word bank, Word mode, Word lun, Word request, Word run) {
    if (bank>=8 || mode!=2 || lun || request!=7 || !run) return 1;
    QueueState q=snapshot(bank);
    if (!bank && beginObservation(&reports,run,q)) return 2;
    if (reports.run!=run) return 3;
    Word rc=beforeF9(&reports,bank,request,q,driveBytes[bank],readFeature02);
    if (rc) return rc;
    volatile Receipt *r=&reports.bank[bank].f9;
    r->before=cursor&511;
    r->queued_before=queued&2047;
    if (r->queued_before || r->before!=reports.bank[bank].get.after || selector || currentTag!=bank || stockFull(bank,4)) {
        reports.stopped=7;
        return 7;
    }
    return 0;
}

Word observeCompletion(Word bank, Word wait, Word word) {
    if (bank>=8 || currentTag!=bank || selector || reports.active!=bank+1) return 1;
    Receipt r=reports.bank[bank].f9;
    r.wait=wait;
    r.word=word;
    r.after=cursor&511;
    r.queued_after=queued&2047;
    if (word==(bank<<16|1) && ((r.after-r.before)&511)==2)
        r.detail=ringWords[(r.before+1)&255]&255;
    Word rc=afterF9(&reports,bank,&r);
    __sync_synchronize();
    return rc;
}
