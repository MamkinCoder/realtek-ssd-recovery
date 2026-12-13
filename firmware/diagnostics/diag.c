#include "diag.h"
_Static_assert(sizeof(Report)==348,"report layout");
static int finish(volatile Report *r,u32 result) {
    r->outcome=result;
    r->seal=CAL_MAGIC ^ r->run;
    return result;
}
int diagnose(volatile Report *r,const Board *b,u32 id,u32 limit) {
    if (!r) return BAD_INPUT;
    r->seal=0;
    for (u32 j=0;j<sizeof(*r)-sizeof(u32);j++) ((volatile unsigned char *)r)[j]=0xff;
    r->magic=CAL_MAGIC;
    r->run=id;
    r->seen=0;
    r->phase=INVALID;
    r->bank=CAL_MISSING;
    r->outcome=CAL_MISSING;
    r->polls=0;
    if (!id || id>0x0fffffffu || !limit || limit>1000000 || !b ||
        !b->context || !b->arm || !b->timer || !b->start || !b->poll)
        return finish(r,BAD_INPUT);
    r->phase=PREPARE;
    Context c={0};
    if (b->context(&c)) return finish(r,IO_ERROR);
    r->context=c;
    if (c.count!=8 || c.irq_enabled!=1 || !c.handler || !c.scale || !c.config_id ||
        !c.clock || !c.strength) return finish(r,BAD_CONTEXT);
    r->phase=ARM;
    u32 tag=id<<4;
    if (b->arm(tag)) return finish(r,IO_ERROR);
    r->phase=WAIT_TIMER;
    for (u32 n=0;;n++) {
        if (n==limit) return finish(r,EXPIRED);
        Timer t={.wait_return=CAL_MISSING};
        r->polls=n+1;
        int rc=b->timer(&t);
        if (rc<0) return finish(r,IO_ERROR);
        if (!rc) continue;
        r->timer=t;
        if (t.tag!=tag) return finish(r,STALE);
        if (t.handler!=c.handler || t.irq_enabled!=1 || t.armed!=1 || t.fired!=1 ||
            t.compare || t.wait_return) return finish(r,BAD_CONTEXT);
        break;
    }
    for (u32 i=0;i<CAL_BANKS;i++) {
        r->phase=START_BANK;
        r->bank=i;
        r->polls=0;
        tag++;
        if (b->start(i,tag)) return finish(r,IO_ERROR);
        r->phase=WAIT_BANK;
        for (u32 n=0;;n++) {
            if (n==limit) return finish(r,EXPIRED);
            Sample s={.bank=CAL_MISSING,.lun=CAL_MISSING,.wait_return=CAL_MISSING,.completion=CAL_MISSING,.setup_status=CAL_MISSING};
            r->polls=n+1;
            int rc=b->poll(&s);
            if (rc<0) return finish(r,IO_ERROR);
            if (!rc) continue;
            if (s.tag!=tag || s.bank!=i || s.lun!=0) return finish(r,STALE);
            if (s.detail_valid>1 || (s.detail_valid && s.detail>255)) return finish(r,BAD_CONTEXT);
            if (!s.detail_valid) s.detail=CAL_MISSING;
            r->sample[i]=s;
            r->seen|=1u<<i;
            if (s.wait_return || (s.completion&65535u) || s.setup_status)
                return finish(r,REJECTED);
            break;
        }
    }
    r->phase=FINISHED;
    return finish(r,OBSERVED);
}
