#ifndef SSD_CAL_DIAG_H
#define SSD_CAL_DIAG_H
#include <stdint.h>
typedef uint32_t u32;
enum { CAL_BANKS=8, CAL_MISSING=0xffffffffu, CAL_MAGIC=0x43414c31 };
enum phase { INVALID, PREPARE, ARM, WAIT_TIMER, START_BANK, WAIT_BANK, FINISHED };
enum outcome { OBSERVED, BAD_INPUT, BAD_CONTEXT, IO_ERROR, EXPIRED, STALE, REJECTED };
typedef struct {
    u32 count, clock, strength, irq_enabled, handler, scale, config_id;
} Context;
typedef struct {
    u32 tag, armed, fired, counter, compare, handler, irq_enabled, wait_return;
} Timer;
typedef struct {
    u32 tag, bank, lun, wait_return, completion, detail, detail_valid, setup_status;
} Sample;
typedef struct {
    u32 magic, run, phase, outcome, bank, seen, polls;
    Context context;
    Timer timer;
    Sample sample[CAL_BANKS];
    u32 seal;
} Report;
typedef struct {
    int (*context)(Context *);
    int (*arm)(u32);
    int (*timer)(Timer *);
    int (*start)(u32,u32);
    int (*poll)(Sample *);
} Board;
int diagnose(volatile Report *, const Board *, u32, u32);
#endif
