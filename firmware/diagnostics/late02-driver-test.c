#include "late02.h"
extern Word observeSetting(Word,Word,Word,Word,Word);
extern Word observeCompletion(Word,Word,Word);
extern void stockZq(Word,Word,Word);
extern Word stockWait(volatile Word *,Word);
extern void stockDelay(Word);
extern volatile uint16_t currentTag;

Word replay(void) {
    Word failed=0;
    for (Word b=0;b<8;b++) {
        currentTag=b;
        if (observeSetting(b,2,0,7,601)) return b*256+2;
        stockZq(2,b,0);
        stockDelay(1);
        Word word=0;
        Word wait=stockWait(&word,b);
        failed|=wait|(word&0x3ffb);
        if (observeCompletion(b,wait,word)) return b*256+3;
    }
    return failed?0xff02:0;
}
