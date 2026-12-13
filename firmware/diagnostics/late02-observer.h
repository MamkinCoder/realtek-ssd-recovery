#include "late02.h"

typedef struct {
    Record bank[8];
    Word run, next, active, stopped;
} Observation;

typedef struct {
    Word cursor, queued, pending;
} QueueState;

Word beginObservation(volatile Observation *, Word, QueueState);
Word beforeF9(volatile Observation *, Word, Word, QueueState, volatile uint8_t *, ReadFeature);
Word afterF9(volatile Observation *, Word, const volatile Receipt *);
