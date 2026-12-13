#include "late02.h"
static const Word ring[]={1,225,65537,225,131073,225,196609,225,262145,225,327681,225,393217,225,458753,225};
static Word mode, calls;
static Word get(Word b, Word addr, volatile uint8_t *dst, volatile Receipt *q) {
    *q=(Receipt){336+2*b,337+2*b,0,0,0,b<<16,0};
    if (addr!=2) return 9;
    if (mode!=3) dst[0]=(mode==2 && b==5)?1:7;
    return mode==4?11:0;
}
static Word f9(Word b, volatile Receipt *q) {
    calls++;
    if (mode==5) return 0x2040;
    *q=(Receipt){337+2*b,339+2*b,0,0,0,ring[b*2] ^ (mode==6?65536:0),ring[b*2+1]};
    return 0;
}
Word suite(void) {
    Receipt stale={337,338,0,2,0,0,0};
    Receipt foreign={337,340,0,0,0,1,225};
    Receipt empty={337,337,0,0,0x2040,0xffff0000,0};
    if (!checkReceipt(&stale,0,1) || !checkReceipt(&foreign,0,1) || !checkReceipt(&empty,0,1)) return 9;
    for (Word b=0;b<8;b++) {
        Receipt read={511,0,0,0,0,b<<16,0};
        Receipt fail={337+2*b,339+2*b,0,0,0,ring[2*b],ring[2*b+1]};
        if (checkReceipt(&read,b,0) || checkReceipt(&fail,b,1) || !checkReceipt(&fail,b,0)) return 10;
        read.queued_before=1;
        if (!checkReceipt(&read,b,0)) return 11;
    }
    volatile Record r;
    for (mode=0;mode<7;mode++) {
        calls=0;
        for (Word b=0;b<8;b++) {
            volatile uint8_t slot[16];
            for (Word i=0;i<16;i++) slot[i]=i<2?4:0;
            Word rc=measure02(&r,mode+1,b,7,slot,mode?get:0,f9);
            for (Word i=0;i<16;i++) {
                if (r.prior[i]!=(i<2?4:0)) return 5;
                if (mode!=4 && slot[i]!=r.prior[i]) return 6;
            }
            if (mode==4 && slot[0]!=7) return 7;
            if (mode>=5) {
                if (rc!=3 || r.finished || !r.valid) return 8;
                continue;
            }
            if (mode>=3) {
                if (rc!=2 || r.valid || r.finished || calls) return 1;
                continue;
            }
            if (rc || r.finished!=mode+1 || r.valid!=(mode!=0)) return 2;
            if (r.mismatch!=(mode==2 && b==5)) return 3;
            if (r.f9.word!=ring[2*b] || r.f9.detail!=225 || r.f9.wait || calls!=b+1) return 4;
        }
    }
    return 0;
}
