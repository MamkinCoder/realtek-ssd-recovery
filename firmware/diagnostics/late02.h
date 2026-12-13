#include <stdint.h>
typedef uint32_t Word;
typedef struct {
    Word before, after, queued_before, queued_after, wait, word, detail;
} Receipt;
Word checkReceipt(const volatile Receipt *, Word bank, Word allow_failure);
typedef struct {
    Word run, bank, requested, get_status;
    uint8_t prior[16], bytes[16];
    Word valid, mismatch, finished;
    Receipt get, f9;
} Record;
typedef Word (*ReadFeature)(Word, Word, volatile uint8_t *, volatile Receipt *);
typedef Word (*Calibrate)(Word, volatile Receipt *);

Word measure02(volatile Record *out, Word run, Word bank, Word requested,
               volatile uint8_t *slot, ReadFeature read, Calibrate calibrate);

Word sample02(volatile Record *out, Word run, Word bank, Word requested,
               volatile uint8_t *slot, ReadFeature read);
