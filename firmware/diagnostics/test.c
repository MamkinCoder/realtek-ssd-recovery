#include "diag.h"
static u32 mode,tag,bank,starts;
static int context(Context *c) {
    *c=(Context){8,16,2,mode!=1,123,700,17};
    return 0;
}
static int arm(u32 t) {tag=t;return 0;}
static int timer(Timer *t) {
    *t=(Timer){tag,1,1,350174,0,123,1,0};
    if (mode==2) return 0;
    if (mode==3) t->tag--;
    if (mode==4) t->handler++;
    return 1;
}
static int start(u32 i,u32 t) {starts++;bank=i;tag=t;return 0;}
static int poll(Sample *s) {
    *s=(Sample){tag,bank,0,0,bank<<16,0xe1,0,0};
    if (mode==5) {s->completion=1;s->detail_valid=1;s->setup_status=0xff02;}
    if (mode==6) s->bank++;
    if (mode==7) return 0;
    if (mode==8) return -1;
    if (mode==9 && bank==3) s->tag--;
    if (mode==10) s->wait_return=1;
    if (mode==11) {s->detail_valid=1;s->detail=256;}
    return 1;
}
int suite(void) {
    Board board={context,arm,timer,start,poll};
    Report r;
    const int expected[]={OBSERVED,BAD_CONTEXT,EXPIRED,STALE,BAD_CONTEXT,REJECTED,STALE,EXPIRED,IO_ERROR,STALE,REJECTED,BAD_CONTEXT};
    for(mode=0;mode<12;mode++) {
        starts=0;
        int rc=diagnose(&r,&board,mode+1,3);
        if (rc!=expected[mode] || r.seal!=(CAL_MAGIC^(mode+1))) return 10+mode;
        if (!mode && (r.seen!=255 || starts!=8 || r.sample[7].detail!=CAL_MISSING)) return 30;
        if (mode>=1 && mode<=4 && starts) return 31;
        if (mode==5 && (r.seen!=1 || starts!=1 || r.sample[0].detail!=0xe1 || r.sample[0].setup_status!=0xff02)) return 32;
        if (mode==9 && (starts!=4 || r.seen!=7 || r.sample[3].tag!=CAL_MISSING)) return 33;
    }
    if (diagnose(&r,&board,0,1)!=BAD_INPUT || r.seen) return 34;
    if (diagnose(&r,&board,1,0)!=BAD_INPUT) return 35;
    return 0;
}
int main(void) {return suite();}
