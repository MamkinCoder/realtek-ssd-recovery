#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int no_execute;

struct recovery_input {
    const char *name;
    uint32_t address;
    size_t offset, length;
};

enum recovery_flow {
    RECOVERY_IN_INIT,
    RECOVERY_STOCK_ALL,
    RECOVERY_CALLBACK_INIT,
    RECOVERY_AUTO_512,
    RECOVERY_SIGNED_STOCK,
    RECOVERY_EXACT_STOCK,
    RECOVERY_EXACT_INIT_ONLY
};

static const struct recovery_input recovery_inputs[] = {
    {"banka1-llf-allocation-state5.ram", 0x80100000, 0, 0x38000},
    {"banka1-llf-allocation-state5.ram", 0x80220000, 0x38000, 0x20000},
    {"config-native-wire-128-remap-off.bin", 0xacf835a0, 0, 4096},
    {"parser_table.bin", 0xacf80000, 0, 4096},
    {"sequencer_table.bin", 0xacf81000, 0, 1024},
    {"parser_sequencer_index_table.bin", 0xacf81400, 0, 285},
    {"seed_table.bin", 0xacf81600, 0, 1024},
    {"bank_imem.ram", 0xacfd4000, 0, 0xcc000}
};

static int recovery_ram(int fd, int write_mode, uint32_t addr, unsigned char *data, unsigned size) {
    return replay_command(fd, write_mode ? 0xfb : 0xfa, size / 4, addr,
                size == 4 ? 4 : 0x10001, write_mode ? -1 : 1, data, size);
}

static int stage_recovery_input(int fd, const struct recovery_input *input, FILE *file, FILE *backup) {
    unsigned char block[512], observed[512];
    for (size_t pos = 0; pos < input->length; pos += sizeof block) {
        if (!recovery_ram(fd, 0, input->address + pos, observed, sizeof observed) ||
            fwrite(observed, 1, sizeof observed, backup) != sizeof observed) return 0;
    }
    if (fflush(backup) || fseek(file, input->offset, SEEK_SET)) return 0;
    for (size_t pos = 0; pos < input->length; pos += sizeof block) {
        size_t count = input->length - pos;
        if (count > sizeof block) count = sizeof block;
        memset(block, 0, sizeof block);
        uint32_t addr = input->address + pos;
        if (fread(block, 1, count, file) != count ||
            !recovery_ram(fd, 1, addr, block, sizeof block) ||
            !recovery_ram(fd, 0, addr, observed, sizeof observed) ||
            memcmp(block, observed, sizeof block)) {
            fprintf(stderr, "Transfer failed: %s at %08x\n", input->name, addr);
            return 0;
        }
    }
    return 1;
}

static int stage_recovery_input_exact(int fd, const struct recovery_input *input, FILE *file) {
    unsigned char block[512], observed[512];
    if (fseek(file, input->offset, SEEK_SET)) return 0;
    for (size_t pos = 0; pos < input->length; pos += sizeof block) {
        size_t count = input->length - pos;
        if (count > sizeof block) count = sizeof block;
        memset(block, 0, sizeof block);
        uint32_t address = input->address + pos;
        if (fread(block, 1, count, file) != count ||
            !recovery_ram(fd, 1, address, block, sizeof block) ||
            !recovery_ram(fd, 0, address, observed, sizeof observed) ||
            memcmp(block, observed, sizeof block)) {
            fprintf(stderr, "Stock input transfer failed: %s at %08x\n", input->name, address);
            return 0;
        }
    }
    return 1;
}

static int wait_for_formatter_transition(int fd, FILE *responses) {
    unsigned char observed[512];
    int saw_active_state = 0;
    for (int attempt = 0; attempt < 80; attempt++) {
        if (!replay_command(fd, 0xfa, 128, 0, 0x00410000, 1, observed, sizeof observed) ||
            fwrite(observed, 1, sizeof observed, responses) != sizeof observed || fflush(responses)) return 0;
        unsigned error = observed[2] | ((unsigned)observed[3] << 8);
        printf("formatter mailbox %d: %02x %02x %04x\n", attempt + 1, observed[0], observed[1], error);
        if (stop_at_state5 && observed[0] == 5 && error == 0) {
            puts("Stopped polling at state 5");
            return 1;
        }
        if (error) {
            fprintf(stderr, "Formatter reported %04x\n", error);
            return 0;
        }
        if (observed[0] != 0) saw_active_state = 1;
        if (saw_active_state && observed[0] == 0 && observed[1] == 100) {
            puts("Formatter completed");
            if (observed[14] == 0xaa && observed[15] == 0x55) {
                fprintf(stderr, "Stock speed-test acknowledgment requested by a profile with speed test disabled\n");
                return 0;
            }
            return 1;
        }
        recovery_delay(750);
    }
    fprintf(stderr, "No formatter completion transition observed\n");
    return 0;
}

static int read_stock_capacity(int fd) {
    unsigned char page[512];
    unsigned char *data = page + 0xbc;
    if (recovery_ram(fd, 0, 0xac003000, page, sizeof page) && data[2] == 0x55 && data[3] == 0xaa) {
        unsigned value = data[0] | ((unsigned)data[1] << 8);
        printf("Stock capacity marker value=%u. Normal boot is still pending.\n", value);
        return value != 0;
    }

    if (!recovery_ram(fd, 0, 0xbfc7fa00, page, sizeof page)) {
        fprintf(stderr, "Stock capacity read unavailable after formatter completion\n");
        return 0;
    }
    data = page + 0x10;
    printf("Stock SPI capacity fallback=%02x%02x%02x%02x. Unverified as user capacity.\n",
           data[3], data[2], data[1], data[0]);
    return 0;
}

static int dispatch_separate_all(int fd, int rom_callback) {
    unsigned char page[512];
    const unsigned char expected[] = {
        0, 0x54, 0x46, 0x4c, 1, 0x54, 0x46, 0x4c,
        0, 0x64, 0, 0, 0, 0x64, 0, 0
    };
    const unsigned char callback_entry[] = {0x40, 0xcf, 0x04, 0x08, 0, 0, 0, 0};
    if (rom_callback && rom_callback != 3 &&
        (!recovery_ram(fd, 0, 0x80100000, page, sizeof page) ||
         memcmp(page + 4, callback_entry, sizeof callback_entry))) {
        fprintf(stderr, "Expected ROM callback image is absent\n");
        return 0;
    }
    for (unsigned attempt = 0; attempt < 8; attempt++) {
        if (!recovery_ram(fd, 0, 0xa0133600, page, sizeof page)) return 0;
        if (page[0x18] || page[0x19] || page[0x1a] || page[0x1b]) {
            fprintf(stderr, "The separate Do LLF has already entered the formatter\n");
            return 0;
        }
        if (!memcmp(page + 0x40, expected, sizeof expected)) {
            puts(rom_callback ? "Patched Init verified. Invoking separate ROM formatter callback." :
                                "Patched Init verified. Sending separate stock Do LLF.");
            return replay_command(fd, 0xfc, rom_callback ? 1 : 0, 0,
                                  rom_callback >= 2 ? 0x0047ffff :
                                  rom_callback ? 0x0047feff : 0x00460000, 0, NULL, 0);
        }
        recovery_delay(750);
    }
    fprintf(stderr, "Patched Init marker missing or inconsistent\n");
    return 0;
}

static int stage_sign_header(int fd, const char *dir, const char *name, uint32_t address, FILE *backup) {
    char path[4096];
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return 0;
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    struct recovery_input input = {name, address, 0, 512};
    int ok = stage_recovery_input(fd, &input, file, backup);
    if (fclose(file)) ok = 0;
    return ok;
}

static int stage_sign_header_exact(int fd, const char *dir, const char *name, uint32_t address) {
    char path[4096];
    unsigned char header[512];
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return 0;
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    int ok = fread(header, 1, sizeof header, file) == sizeof header && fgetc(file) == EOF;
    if (fclose(file)) ok = 0;
    if (!ok) return 0;
    printf("Staging signed header %s at %08x\n", name, address);
    fflush(stdout);
    return recovery_ram(fd, 1, address, header, sizeof header);
}

static int stage_runtime_exact(int fd, const char *dir) {
    char path[4096];
    unsigned char chunk[4096], observed[4096];
    if (snprintf(path, sizeof path, "%s/bank_imem.ram", dir) >= (int)sizeof path) return 0;
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    for (unsigned offset = 0; offset < 0xcc000; offset += sizeof chunk) {
        uint32_t address = 0xacfd4000 + offset;
        if (fread(chunk, 1, sizeof chunk, file) != sizeof chunk ||
            !replay_command(fd, 0xfb, 1024, address, 0x00010008, -1, chunk, sizeof chunk) ||
            !replay_command(fd, 0xfa, 1024, address, 0x00010008, 1, observed, sizeof observed) ||
            memcmp(chunk, observed, sizeof chunk)) {
            fprintf(stderr, "Stock runtime upload failed at %08x\n", address);
            fclose(file);
            return 0;
        }
    }
    int ok = fgetc(file) == EOF;
    if (fclose(file)) ok = 0;
    if (ok) puts("Stock runtime image staged and verified");
    return ok;
}

static int notify_sign_header_exact(int fd, FILE *responses);

static int run_exact_do_llf(int fd, const char *dir, FILE *responses, int skip_sign) {
    interleave_mode = 0;
    if (!stage_sign_header_exact(fd, dir, "bank-imem-sign-header-candidate.bin", 0xacfd4000) ||
        !stage_sign_header_exact(fd, dir, "bank-imem-a1sign-header-candidate.bin", 0xacfd4200) ||
        (!skip_sign && !notify_sign_header_exact(fd, responses)) ||
        !stage_runtime_exact(fd, dir) ||
        !replay_command(fd, 0xfc, 0, 0, 0x00460000, 0, NULL, 0)) return 0;
    return wait_for_formatter_transition(fd, responses) && read_stock_capacity(fd);
}

static int notify_sign_header(int fd, FILE *responses, int *callback_armed) {
    unsigned char reply[512], rom_page[512];
    if (!recovery_ram(fd, 0, 0x80200000, rom_page, sizeof rom_page)) return 0;
    unsigned before = rom_page[0x1c4];
    printf("ROM callback flag before sign notification: %02x\n", before);
    if (!replay_command(fd, 0xfc, 0, 0, 0x0060ee02, 0, NULL, 0)) return 0;
    recovery_delay(1000);
    for (int attempt = 0; attempt < 10; attempt++) {
        recovery_delay(1000);
        if (!replay_command(fd, 0xfa, 128, 0, 0x00410000, 1, reply, sizeof reply) ||
            fwrite(reply, 1, sizeof reply, responses) != sizeof reply || fflush(responses)) return 0;
        unsigned error = reply[2] | ((unsigned)reply[3] << 8);
        printf("sign notification %d: %02x %02x %04x\n", attempt + 1, reply[0], reply[1], error);
        if (error) return 0;
        if (reply[0] == 0 && reply[1] == 100) break;
        if (attempt == 9) return 0;
    }
    if (!recovery_ram(fd, 0, 0x80200000, rom_page, sizeof rom_page)) return 0;
    printf("ROM callback flag after sign notification: %02x changed=%d\n",
           rom_page[0x1c4], (before ^ rom_page[0x1c4]) & 2 ? 1 : 0);
    if (callback_armed) *callback_armed = (rom_page[0x1c4] & 2) != 0;
    return 1;
}

static int notify_sign_header_exact(int fd, FILE *responses) {
    unsigned char reply[512];
    if (!replay_command(fd, 0xfc, 0, 0, 0x0060ee02, 0, NULL, 0)) {
#ifdef RECOVERY_HAS_SCSI_SENSE
        unsigned char sense[96] = {0};
        unsigned char cdb[6] = {3, 0, 0, 0, sizeof sense, 0};
        int ok = scsi(fd, cdb, sizeof cdb, 1, sense, sizeof sense);
        printf("Sign notification SCSI sense available=%d key=%02x asc=%02x ascq=%02x\n",
               ok, sense[2] & 15, sense[12], sense[13]);
#endif
        return 0;
    }
    recovery_delay(1000);
    for (int attempt = 0; attempt < 10; attempt++) {
        recovery_delay(1000);
        if (!replay_command(fd, 0xfa, 128, 0, 0x00410000, 1, reply, sizeof reply) ||
            fwrite(reply, 1, sizeof reply, responses) != sizeof reply || fflush(responses)) return 0;
        unsigned error = reply[2] | ((unsigned)reply[3] << 8);
        printf("sign notification %d: %02x %02x %04x\n", attempt + 1, reply[0], reply[1], error);
        if (error) return 0;
        if (reply[0] == 0 && reply[1] == 100) return 1;
    }
    return 0;
}

static int run_signed_notify_after_init(int fd, const char *dir, FILE *backup, FILE *responses) {
    unsigned char marker[512];
    const unsigned char expected[] = {
        0, 0x54, 0x46, 0x4c, 1, 0x54, 0x46, 0x4c,
        0, 0x64, 0, 0, 0, 0x64, 0, 0
    };
    if (!recovery_ram(fd, 0, 0xa0133600, marker, sizeof marker) ||
        memcmp(marker + 0x40, expected, sizeof expected) ||
        marker[0x18] || marker[0x19] || marker[0x1a] || marker[0x1b]) {
        fprintf(stderr, "Init marker missing or formatter already active\n");
        return 0;
    }
    int callback_armed = 0;
    return stage_sign_header(fd, dir, "bank-imem-sign-header-candidate.bin", 0xacfd4000, backup) &&
           stage_sign_header(fd, dir, "bank-imem-a1sign-header-candidate.bin", 0xacfd4200, backup) &&
           notify_sign_header(fd, responses, &callback_armed) && callback_armed;
}

static int stage_runtime_after_init(int fd, const char *dir, FILE *backup) {
    unsigned char marker[512], header[512], expected[512];
    const unsigned char expected_marker[] = {
        0, 0x54, 0x46, 0x4c, 1, 0x54, 0x46, 0x4c,
        0, 0x64, 0, 0, 0, 0x64, 0, 0
    };
    if (!recovery_ram(fd, 0, 0xa0133600, marker, sizeof marker) ||
        memcmp(marker + 0x40, expected_marker, sizeof expected_marker) ||
        marker[0x18] || marker[0x19] || marker[0x1a] || marker[0x1b]) return 0;
    const char *names[] = {"bank-imem-sign-header-candidate.bin", "bank-imem-a1sign-header-candidate.bin"};
    const uint32_t addresses[] = {0xacfd4000, 0xacfd4200};
    char path[4096];
    for (size_t i = 0; i < 2; i++) {
        if (snprintf(path, sizeof path, "%s/%s", dir, names[i]) >= (int)sizeof path) return 0;
        FILE *file = fopen(path, "rb");
        if (!file) return 0;
        int valid = fread(expected, 1, sizeof expected, file) == sizeof expected && fgetc(file) == EOF;
        if (fclose(file)) valid = 0;
        if (!valid || !recovery_ram(fd, 0, addresses[i], header, sizeof header) ||
            memcmp(header, expected, sizeof header)) return 0;
    }
    if (snprintf(path, sizeof path, "%s/bank_imem.ram", dir) >= (int)sizeof path) return 0;
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    struct recovery_input runtime = {"bank_imem.ram", 0xacfd4000, 0, 0xcc000};
    int ok = stage_recovery_input(fd, &runtime, file, backup);
    if (fclose(file)) ok = 0;
    if (ok) puts("Runtime bank image staged and byte-verified after Init");
    return ok;
}

static int run_manual_callback_after_init(int fd, FILE *backup) {
    unsigned char marker[512], flags[512], pointer[512], stub[512], body[512], observed[512];
    const unsigned char expected_marker[] = {
        0, 0x54, 0x46, 0x4c, 1, 0x54, 0x46, 0x4c,
        0, 0x64, 0, 0, 0, 0x64, 0, 0
    };
    const unsigned char expected_stub[] = {
        0x13, 0xa0, 0x18, 0x3c, 0x46, 0x4c, 0x19, 0x3c,
        0x06, 0x53, 0x39, 0x37, 0x18, 0x36, 0x19, 0xaf,
        0x5d, 0x66, 0x04, 0x08, 0, 0, 0, 0
    };
    const unsigned char callback_address[] = {0xc0, 0x34, 0x13, 0xa0};
    unsigned char blank[512] = {0};
    if (!recovery_ram(fd, 0, 0xa0133600, marker, sizeof marker) ||
        !recovery_ram(fd, 0, 0x80200000, flags, sizeof flags) ||
        !recovery_ram(fd, 0, 0x80203400, pointer, sizeof pointer) ||
        !recovery_ram(fd, 0, 0xa0133400, stub, sizeof stub) ||
        !recovery_ram(fd, 0, 0xa0234200, body, sizeof body) ||
        memcmp(marker + 0x40, expected_marker, sizeof expected_marker) ||
        marker[0x18] || marker[0x19] || marker[0x1a] || marker[0x1b] ||
        (flags[0x1c4] & 2) || memcmp(pointer + 0x70, blank, 4) ||
        memcmp(stub + 0xc0, expected_stub, sizeof expected_stub) ||
        !memcmp(body + 0x60, blank, 32)) {
        fprintf(stderr, "Manual callback preflight failed\n");
        return 0;
    }
    if (fwrite(flags, 1, sizeof flags, backup) != sizeof flags ||
        fwrite(pointer, 1, sizeof pointer, backup) != sizeof pointer || fflush(backup)) return 0;
    memcpy(pointer + 0x70, callback_address, sizeof callback_address);
    if (!recovery_ram(fd, 1, 0x80203400, pointer, sizeof pointer) ||
        !recovery_ram(fd, 0, 0x80203400, observed, sizeof observed) ||
        memcmp(observed, pointer, sizeof observed)) return 0;
    flags[0x1c4] |= 2;
    if (!recovery_ram(fd, 1, 0x80200000, flags, sizeof flags) ||
        !recovery_ram(fd, 0, 0x80200000, observed, sizeof observed) ||
        memcmp(observed, flags, sizeof observed)) return 0;
    puts("Manual callback pointer and flag verified. Sending separate FC/46 All.");
    return replay_command(fd, 0xfc, 0, 0, 0x00460000, 0, NULL, 0);
}

static int run_entry_trampoline_after_init(int fd, FILE *backup) {
    unsigned char marker[512], flags[512], pointer[512], stub[512], body[512], entry[512], observed[512];
    const unsigned char expected_marker[] = {
        0, 0x54, 0x46, 0x4c, 1, 0x54, 0x46, 0x4c,
        0, 0x64, 0, 0, 0, 0x64, 0, 0
    };
    const unsigned char expected_entry[] = {
        0x64, 0x6c, 0x6f, 0x47, 0x50, 0xff, 0x02, 0x3c,
        0x20, 0x10, 0x42, 0x8c, 0x08, 0x00, 0x42, 0x30,
        0x0d, 0x00, 0x40, 0x10
    };
    const unsigned char expected_stub[] = {
        0x13, 0xa0, 0x18, 0x3c, 0x46, 0x4c, 0x19, 0x3c,
        0x06, 0x53, 0x39, 0x37, 0x18, 0x36, 0x19, 0xaf,
        0x5d, 0x66, 0x04, 0x08, 0, 0, 0, 0
    };
    const unsigned char trampoline[] = {
        0x13, 0xa0, 0x19, 0x3c, 0xc0, 0x34, 0x39, 0x37,
        0x08, 0x00, 0x20, 0x03, 0, 0, 0, 0
    };
    unsigned char blank[512] = {0};
    if (!recovery_ram(fd, 0, 0xa0133600, marker, sizeof marker) ||
        !recovery_ram(fd, 0, 0x80200000, flags, sizeof flags) ||
        !recovery_ram(fd, 0, 0x80203400, pointer, sizeof pointer) ||
        !recovery_ram(fd, 0, 0xa0133400, stub, sizeof stub) ||
        !recovery_ram(fd, 0, 0xa0234200, body, sizeof body) ||
        !recovery_ram(fd, 0, 0x80100000, entry, sizeof entry) ||
        memcmp(marker + 0x40, expected_marker, sizeof expected_marker) ||
        marker[0x18] || marker[0x19] || marker[0x1a] || marker[0x1b] ||
        (flags[0x1c4] & 2) || memcmp(pointer + 0x70, blank, 4) ||
        memcmp(stub + 0xc0, expected_stub, sizeof expected_stub) ||
        !memcmp(body + 0x60, blank, 32) ||
        memcmp(entry, expected_entry, sizeof expected_entry)) {
        fprintf(stderr, "Entry trampoline preflight failed\n");
        return 0;
    }
    if (fwrite(flags, 1, sizeof flags, backup) != sizeof flags ||
        fwrite(entry, 1, sizeof entry, backup) != sizeof entry || fflush(backup)) return 0;
    memcpy(entry + 4, trampoline, sizeof trampoline);
    if (!recovery_ram(fd, 1, 0x80100000, entry, sizeof entry) ||
        !recovery_ram(fd, 0, 0x80100000, observed, sizeof observed) ||
        memcmp(observed, entry, sizeof observed)) return 0;
    flags[0x1c4] |= 2;
    if (!recovery_ram(fd, 1, 0x80200000, flags, sizeof flags) ||
        !recovery_ram(fd, 0, 0x80200000, observed, sizeof observed) ||
        memcmp(observed, flags, sizeof observed)) return 0;
    puts("Entry trampoline and callback flag verified. Sending separate FC/46 All.");
    return replay_command(fd, 0xfc, 0, 0, 0x00460000, 0, NULL, 0);
}

static int reexecute_staged_trampoline(int fd, const char *dir, uint32_t selector) {
    unsigned char marker[512], entry[512], runtime[512], expected[512], stub[512], body[512];
    const unsigned char expected_marker[] = {
        0, 0x54, 0x46, 0x4c, 1, 0x54, 0x46, 0x4c,
        0, 0x64, 0, 0, 0, 0x64, 0, 0
    };
    const unsigned char trampoline[] = {
        0x13, 0xa0, 0x19, 0x3c, 0xc0, 0x34, 0x39, 0x37,
        0x08, 0x00, 0x20, 0x03, 0, 0, 0, 0
    };
    const unsigned char expected_stub[] = {
        0x13, 0xa0, 0x18, 0x3c, 0x46, 0x4c, 0x19, 0x3c,
        0x06, 0x53, 0x39, 0x37, 0x18, 0x36, 0x19, 0xaf,
        0x5d, 0x66, 0x04, 0x08, 0, 0, 0, 0
    };
    unsigned char blank[32] = {0};
    if (!recovery_ram(fd, 0, 0xa0133600, marker, sizeof marker) ||
        !recovery_ram(fd, 0, 0x80100000, entry, sizeof entry) ||
        !recovery_ram(fd, 0, 0xa0133400, stub, sizeof stub) ||
        !recovery_ram(fd, 0, 0xa0234200, body, sizeof body) ||
        memcmp(marker + 0x40, expected_marker, sizeof expected_marker) ||
        marker[0x18] || marker[0x19] || marker[0x1a] || marker[0x1b] ||
        memcmp(entry + 4, trampoline, sizeof trampoline) ||
        memcmp(stub + 0xc0, expected_stub, sizeof expected_stub) ||
        !memcmp(body + 0x60, blank, sizeof blank)) return 0;
    char path[4096];
    if (snprintf(path, sizeof path, "%s/bank_imem.ram", dir) >= (int)sizeof path) return 0;
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    int ok = fread(expected, 1, sizeof expected, file) == sizeof expected &&
             !fseek(file, 0xcc000 - sizeof expected, SEEK_SET) &&
             fread(runtime, 1, sizeof runtime, file) == sizeof runtime && fgetc(file) == EOF;
    if (fclose(file)) ok = 0;
    if (!ok || !recovery_ram(fd, 0, 0xacfd4000, entry, sizeof entry) ||
        memcmp(entry, expected, sizeof entry) ||
        !recovery_ram(fd, 0, 0xacfd4000 + 0xcc000 - sizeof runtime, entry, sizeof entry) ||
        memcmp(entry, runtime, sizeof entry)) return 0;
    printf("Patched entry and runtime image boundaries verified. Sending FC/%02x.\n", (selector >> 16) & 0xff);
    return replay_command(fd, 0xfc, 1, 0, selector, 0, NULL, 0);
}

static int verify_staged_input(int fd, const struct recovery_input *input, FILE *file) {
    unsigned char expected[512], actual[512];
    if (fseek(file, input->offset, SEEK_SET)) return 0;
    for (size_t pos = 0; pos < input->length; pos += sizeof expected) {
        size_t count = input->length - pos;
        if (count > sizeof expected) count = sizeof expected;
        memset(expected, 0, sizeof expected);
        if (fread(expected, 1, count, file) != count ||
            !recovery_ram(fd, 0, input->address + pos, actual, sizeof actual) ||
            memcmp(expected, actual, sizeof actual)) return 0;
    }
    return 1;
}

static int run_recovery(int fd, FILE **files, FILE *backup, FILE *responses, enum recovery_flow flow, const char *dir) {
    unsigned char observed[512], blank[512] = {0}, tag_bytes[] = {0x35, 0x49, 0x42, 0x53};
    int exact = flow == RECOVERY_EXACT_STOCK || flow == RECOVERY_EXACT_INIT_ONLY;
    if (exact) interleave_mode = 0;
    for (size_t i = 0; i < sizeof recovery_inputs / sizeof *recovery_inputs; i++) {
        if ((flow == RECOVERY_SIGNED_STOCK || exact) &&
            i == sizeof recovery_inputs / sizeof *recovery_inputs - 1) continue;
        if (phase == 2) {
            if (!verify_staged_input(fd, &recovery_inputs[i], files[i])) {
                if (i < 3 || i > 6) return 0;
                printf("Restore volatile table after reboot at %08x\n", recovery_inputs[i].address);
                if (!stage_recovery_input(fd, &recovery_inputs[i], files[i], backup)) return 0;
            }
        } else if (exact) {
            if (!stage_recovery_input_exact(fd, &recovery_inputs[i], files[i])) return 0;
        } else if (!stage_recovery_input(fd, &recovery_inputs[i], files[i], backup)) return 0;
    }
    if (!exact && phase != 2 &&
        (!recovery_ram(fd, 0, 0xad00bff8, observed, 4) ||
         fwrite(observed, 1, 4, backup) != 4 || fflush(backup) ||
         !recovery_ram(fd, 1, 0xad00bff8, tag_bytes, 4) ||
         !recovery_ram(fd, 0, 0xad00bff8, observed, 4) || memcmp(observed, tag_bytes, 4) ||
         !recovery_ram(fd, 0, 0xa0133600, observed, 512) || memcmp(observed, blank, 512))) return 0;
    if (phase == 1) {
        puts("Staged and verified; no execute issued.");
        return 1;
    }
    if (phase == 2 &&
        (!recovery_ram(fd, 0, 0xad00bff8, observed, 4) ||
         memcmp(observed, tag_bytes, 4) ||
         !recovery_ram(fd, 0, 0xa0135c00, observed, 512) ||
         memcmp(observed, blank, 512))) return 0;
    if (!no_execute && !replay_command(fd, 0xfc, 1, 0, 0x00440003, 0, NULL, 0)) return 0;
    recovery_delay(2000);
    if (!replay_command(fd, 0xfa, 128, 0, 0x00410000, 1, observed, 512) ||
        fwrite(observed, 1, 512, responses) != 512 || fflush(responses)) return 0;
    if (exact && prestage_headers &&
        (!stage_sign_header_exact(fd, dir, "bank-imem-sign-header-candidate.bin", 0xacfd4000) ||
         !stage_sign_header_exact(fd, dir, "bank-imem-a1sign-header-candidate.bin", 0xacfd4200))) return 0;
    if (!replay_command(fd, 0xfc, 1, 0, 0x0047ffff, 0, NULL, 0)) return 0;
    if (native_probe_only) return 1;
    if (flow == RECOVERY_CALLBACK_INIT) {
        puts("Init command accepted. Read Init completion in a fresh USB session before formatting.");
        return 1;
    }
    recovery_delay(7000);
    if (flow == RECOVERY_EXACT_INIT_ONLY) return 1;
    if (flow == RECOVERY_EXACT_STOCK) {
        interleave_mode = 0;
        puts("Stock Do LLF transport without SCSI READ probes");
        fflush(stdout);
        if ((!prestage_headers &&
             (!stage_sign_header_exact(fd, dir, "bank-imem-sign-header-candidate.bin", 0xacfd4000) ||
              !stage_sign_header_exact(fd, dir, "bank-imem-a1sign-header-candidate.bin", 0xacfd4200))) ||
            !notify_sign_header_exact(fd, responses) ||
            !stage_runtime_exact(fd, dir)) return 0;
    } else if (flow == RECOVERY_SIGNED_STOCK) {
        if (!stage_sign_header(fd, dir, "bank-imem-sign-header-candidate.bin", 0xacfd4000, backup) ||
            !stage_sign_header(fd, dir, "bank-imem-a1sign-header-candidate.bin", 0xacfd4200, backup) ||
            !notify_sign_header(fd, responses, NULL) ||
            !stage_recovery_input(fd, &recovery_inputs[sizeof recovery_inputs / sizeof *recovery_inputs - 1],
                                  files[sizeof recovery_inputs / sizeof *recovery_inputs - 1], backup)) return 0;
    }
    if (flow == RECOVERY_EXACT_STOCK) {
        if (!replay_command(fd, 0xfc, 0, 0, 0x00460000, 0, NULL, 0)) return 0;
    } else if ((flow == RECOVERY_STOCK_ALL || flow == RECOVERY_SIGNED_STOCK) &&
        !dispatch_separate_all(fd, 0)) return 0;
    if (!wait_for_formatter_transition(fd, responses)) return 0;
    return stop_at_state5 || read_stock_capacity(fd);
}

static int recovery_from_directory(int fd, const char *dir, FILE *backup, FILE *responses, enum recovery_flow flow) {
    FILE *files[sizeof recovery_inputs / sizeof *recovery_inputs] = {0};
    int ok = 0;
    int exact = flow == RECOVERY_EXACT_STOCK || flow == RECOVERY_EXACT_INIT_ONLY;
    for (size_t i = 0; i < sizeof files / sizeof *files; i++) {
        const struct recovery_input *input = &recovery_inputs[i];
        const char *name = input->name;
        if ((flow == RECOVERY_STOCK_ALL || flow == RECOVERY_SIGNED_STOCK) && i < 2) name = "banka1-llf-explicit-all.ram";
        if (exact && i < 2) name = "banka1-llf-stock.ram";
        if (flow == RECOVERY_CALLBACK_INIT && i < 2) name = "banka1-llf-callback-all.ram";
        if (flow == RECOVERY_AUTO_512 && i < 2) name = "parser-submit-linked.ram";
        if (flow != RECOVERY_IN_INIT && i == 2) name = "config-native-wire-512-remap-off.bin";
        if (exact && i == 2) name = "config-windows-payload-run.bin";
        char path[4096];
        if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) goto done;
        files[i] = fopen(path, "rb");
        long length = i < 2 ? 0x58000 : (long)input->length;
        if (!files[i] || fseek(files[i], 0, SEEK_END) || ftell(files[i]) != length) {
            fprintf(stderr, "Invalid recovery input: %s\n", path);
            goto done;
        }
    }
    ok = run_recovery(fd, files, backup, responses, flow, dir);
done:
    for (size_t i = 0; i < sizeof files / sizeof *files; i++) if (files[i]) fclose(files[i]);
    return ok;
}
