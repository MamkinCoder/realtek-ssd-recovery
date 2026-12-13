#include "late02-observer.h"

extern Word observeSetting(Word,Word,Word,Word,Word);
extern Word observeCompletion(Word,Word,Word);
extern void stockZq(Word,Word,Word);
extern Word stockWait(volatile Word *,Word);
extern void stockDelay(Word);
extern void stockError(Word,Word,Word);
extern volatile uint16_t currentTag;
extern volatile Observation reports;

enum { CAPTURED=0xd201, INCOMPLETE=0xd202, INVALID_INPUT=0xd203, ZQ_FAILURE=0xff02 };

static Word collectBanks(Word mode, Word banks, Word luns, Word request, Word run) {
    if (mode!=2 || banks!=8 || luns!=1 || request!=7 || !run || reports.run)
        return INVALID_INPUT;
    Word failed=0;
    for (Word b=0;b<banks;b++) {
        currentTag=b;
        if (observeSetting(b,mode,0,request,run)) return INCOMPLETE;
        stockZq(mode,b,0);
        stockDelay(1);
        Word word=UINT32_MAX;
        Word wait=stockWait(&word,b);
        if (observeCompletion(b,wait,word)) return INCOMPLETE;
        if (wait || (word&0x3ffb)) {
            stockError(b,0,ZQ_FAILURE);
            failed=1;
        }
    }
    return failed?ZQ_FAILURE:CAPTURED;
}

typedef struct {
    Word setupReturn, txReturn, run;
} Trial;

extern volatile uint8_t replyWords;

Word captureBanks(Word mode, Word banks, Word luns, Word request, const Trial *trial) {
    if (!trial || (trial->setupReturn&0x7fffffff)!=0x12b048 || (trial->txReturn&0x7fffffff)!=0x11a2fc)
        return UINT32_MAX;
    if (replyWords) return INCOMPLETE;
    Word run=trial->run;
    Word status=collectBanks(mode,banks,luns,request,run);
    if (status!=ZQ_FAILURE) stockError(0,0,status);
    return status;
}
