#include "late02.h"

Word sample02(volatile Record *out, Word run, Word bank, Word requested,
               volatile uint8_t *slot, ReadFeature read) {
    if (!slot || !out || !run || bank >= 8 || requested > 7) return 1;
    out->finished = 0;
    out->run = run;
    out->bank = bank;
    out->requested = requested;
    out->get_status = UINT32_MAX;
    out->get = out->f9 = (Receipt){UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX};
    out->valid = out->mismatch = 0;
    for (Word i=0; i<16; i++) {
        out->prior[i] = slot[i];
        out->bytes[i] = 0xa5;
    }
    if (read) {
        for (Word i=0; i<16; i++) slot[i] = 0xa5;
        out->get_status = read(bank, 2, slot, &out->get);
        if (out->get_status || checkReceipt(&out->get,bank,0)) return 2;
        for (Word i=0; i<16; i++) {
            out->bytes[i] = slot[i];
            slot[i] = out->prior[i];
        }
        if (out->bytes[0]==0xa5) return 2;
        out->valid = 1;
        out->mismatch = out->bytes[0]!=requested;
    }
    return 0;
}

Word measure02(volatile Record *out, Word run, Word bank, Word requested,
               volatile uint8_t *slot, ReadFeature read, Calibrate calibrate) {
    if (!calibrate) return 1;
    Word rc=sample02(out,run,bank,requested,slot,read);
    if (rc) return rc;
    if (calibrate(bank, &out->f9)) return 3;
    if (checkReceipt(&out->f9,bank,1) || (read && out->get.after!=out->f9.before)) return 3;
    out->finished = run;
    return 0;
}

Word checkReceipt(const volatile Receipt *r, Word bank, Word allow_failure) {
    if (!r || bank>=8 || r->queued_before || r->queued_after || r->wait) return 1;
    if (r->before>511 || r->after>511 || (r->word>>16)!=bank) return 2;
    Word status = r->word & 65535;
    if (status && !(allow_failure && status==1 && r->detail<=255)) return 3;
    if (((r->after-r->before)&511) != 1+status) return 4;
    return 0;
}
