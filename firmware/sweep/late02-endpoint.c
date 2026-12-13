#include "late02.h"
extern void stockSet(Word,Word,Word,Word);
extern void stockZq(Word,Word,Word);
extern Word stockWait(volatile Word *,Word);
extern void stockDelay(Word);
extern void stockError(Word,Word,Word);
extern Word stockFull(Word,Word);
extern volatile uint16_t currentTag;
extern volatile uint8_t selector,replyWords;
extern volatile Word reports[256],cursor,queued,ringWords[256];
extern const uint8_t settings[1000][4];

static Word command(Word addr,Word value,Word phase) {
    reports[3]=phase;
    if (selector || currentTag || (queued&2047) || stockFull(0,addr?5:4)) return 0x10000;
    Word before=cursor&511;
    if (addr) stockSet(2,0,addr,value);
    else stockZq(2,0,0);
    stockDelay(1);
    volatile Word result=UINT32_MAX;
    Word wait=stockWait(&result,0);
    __sync_synchronize();
    Word delta=(cursor-before)&511;
    if (wait || result>1 || delta!=result+1 || (queued&2047) || currentTag || selector) return 0x20000;
    Word detail=result?ringWords[(before+1)&255]:0;
    if (detail>255) return 0x30000;
    return result|(detail<<8);
}

Word captureBanks(Word mode,Word banks,Word luns,Word request,const Word *trial) {
    if (!trial || (trial[0]&0x7fffffff)!=0x12b048 || (trial[1]&0x7fffffff)!=0x11a2fc)
        return UINT32_MAX;
    if (replyWords) return 0xd202;
    Word code=0xd203;
    if (mode==2 && banks==8 && luns==1 && request==1 && trial[2]==607 && !reports[0]) {
        reports[0]=607;
        currentTag=0;
        code=0xd202;
        Word remaining=100;
        for (Word i=0;i<1000;i++) {
            const uint8_t *p=settings[i];
            Word reverse=p[0]&128;
            Word drive=p[0]&127;
            Word rc=command(reverse?2:16,reverse?p[1]:drive,1);
            if (!rc) {
                stockDelay(p[2]);
                rc=command(reverse?16:2,reverse?drive:p[1],2);
            }
            if (!rc) {
                stockDelay(p[3]);
                rc=command(0,0,3);
            }
            reports[4]=rc;
            __sync_synchronize();
            if (rc>65535 || reports[3]!=3) break;
            ((volatile uint8_t *)(reports+6))[i]=rc>>8;
            __sync_synchronize();
            reports[1]=i+1;
            if (!rc) {
                code=0xd201;
                break;
            }
            if (--remaining==0) {
                remaining=100;
                reports[5]=i+1;
                stockDelay(100);
            }
            if (i==999) code=0xff02;
        }
        reports[2]=code;
        __sync_synchronize();
    }
    stockError(0,0,code);
    return code;
}
