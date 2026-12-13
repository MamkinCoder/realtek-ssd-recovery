#include "late02-observer.h"

_Static_assert(sizeof(Observation)<=1024,"report space");
_Static_assert(sizeof(Record)==116,"report format");

static Word stop(volatile Observation *o,Word code) {
    if (!o->stopped) o->stopped=code;
    return o->stopped;
}

Word beginObservation(volatile Observation *o,Word run,QueueState q) {
    if (!o || !run || o->run || q.cursor>511 || q.queued || q.pending) return 1;
    o->next=0;
    o->active=0;
    o->stopped=0;
    o->run=run;
    return 0;
}

Word beforeF9(volatile Observation *o,Word bank,Word request,QueueState q,
              volatile uint8_t *slot,ReadFeature read) {
    if (!o || !o->run) return 1;
    if (o->stopped || o->active || bank!=o->next || bank>=8 || !read)
        return stop(o,2);
    if (q.queued || q.pending || q.cursor>511 || (bank && o->bank[bank-1].f9.after!=q.cursor))
        return stop(o,3);
    o->active=bank+1;
    volatile Record *r=&o->bank[bank];
    Word rc=sample02(r,o->run,bank,request,slot,read);
    if (rc || r->get.before!=q.cursor) return stop(o,4);
    return 0;
}

Word afterF9(volatile Observation *o,Word bank,const volatile Receipt *receipt) {
    if (!o || !o->run) return 1;
    if (o->stopped || bank>=8 || bank!=o->next || o->active!=bank+1 || !receipt)
        return stop(o,5);
    volatile Record *r=&o->bank[bank];
    r->f9=*receipt;
    if (checkReceipt(&r->f9,bank,1) || r->get.after!=r->f9.before) return stop(o,6);
    r->finished=o->run;
    o->next=bank+1;
    o->active=0;
    return 0;
}
