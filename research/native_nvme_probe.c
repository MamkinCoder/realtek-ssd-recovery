#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/nvme_ioctl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int read_hex(const char *path, unsigned *out) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int ok = fscanf(f, "%x", out) == 1;
    fclose(f);
    return ok;
}

static int target(char *path, size_t size) {
    DIR *dir = opendir("/sys/class/nvme");
    if (!dir) return -1;
    int found = 0;
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        if (strncmp(entry->d_name, "nvme", 4)) continue;
        char vendor_path[256], device_path[256];
        if (snprintf(vendor_path, sizeof vendor_path, "/sys/class/nvme/%s/device/vendor", entry->d_name) >= (int)sizeof vendor_path ||
            snprintf(device_path, sizeof device_path, "/sys/class/nvme/%s/device/device", entry->d_name) >= (int)sizeof device_path) continue;
        unsigned vendor = 0, device = 0;
        if (!read_hex(vendor_path, &vendor) || !read_hex(device_path, &device)) continue;
        if (vendor != 0x10ec || device != 0x5765) continue;
        if (snprintf(path, size, "/dev/%s", entry->d_name) >= (int)size) { closedir(dir); return -4; }
        found++;
    }
    closedir(dir);
    return found == 1 ? 0 : found == 0 ? -2 : -3;
}

static void hex_data(const unsigned char *data, int count) {
    for (int i = 0; i < count; i++) printf("%02x", data[i]);
}

static int run(int fd, const char *name, uint8_t opcode, uint32_t cdw10, uint32_t cdw12, uint32_t cdw13, int read_data) {
    void *buffer = NULL;
    if (posix_memalign(&buffer, 4096, 4096)) return -1;
    int erase_snapshot = !strcmp(name, "erase-snapshot");
    int measure_transfer = erase_snapshot || cdw13 == 0x00810000 || cdw13 == 0x00800001 || !strcmp(name, "mode") || !strcmp(name, "llf-product-tag");
    size_t read_bytes = !read_data ? 0 : opcode == 0x06 ? 4096 : cdw13 == 4 ? 4 : 512;
    memset(buffer, measure_transfer ? 0xa5 : 0, 4096);
    struct nvme_admin_cmd command = {0};
    command.opcode = opcode;
    command.addr = read_data ? (uint64_t)(uintptr_t)buffer : 0;
    command.data_len = read_bytes;
    command.cdw10 = cdw10;
    command.cdw12 = cdw12;
    command.cdw13 = cdw13;
    command.timeout_ms = 5000;
    int rc = ioctl(fd, NVME_IOCTL_ADMIN_CMD, &command);
    int saved_errno = rc < 0 ? errno : 0;
    printf("{\"op\":\"%s\",\"opcode\":%u,\"cdw10\":%u,\"cdw12\":%u,\"cdw13\":%u,\"rc\":%d,\"errno\":%d,\"result\":%u", name, opcode, cdw10, cdw12, cdw13, rc, saved_errno, command.result);
    if (read_data && rc == 0) {
        if (opcode == 0x06) {
            const unsigned char *data = buffer;
            printf(",\"npss\":%u,\"apsta\":%u", data[263], data[265]);
        }
        if (measure_transfer) {
            const unsigned char *data = buffer;
            size_t changed = 0;
            for (size_t i = 0; i < read_bytes; i++) changed += data[i] != 0xa5;
            printf(",\"changed\":%zu", changed);
        }
        int count = read_bytes < 64 ? (int)read_bytes : strcmp(name, "flashid-response") ? 64 : 128;
        if (!strcmp(name, "llf-marker")) count = 128;
        if (erase_snapshot || !strcmp(name, "llf-debug") || !strcmp(name, "llf-marker-full")) count = (int)read_bytes;
        printf(",\"first%d\":\"", count);
        hex_data(buffer, count);
        printf("\"");
    }
    printf("}\n");
    fflush(stdout);
    free(buffer);
    return rc;
}

int main(int argc, char **argv) {
    if (argc != 2 || (strcmp(argv[1], "mode") && strcmp(argv[1], "fwmode") && strcmp(argv[1], "fwmode-set2") && strcmp(argv[1], "fwmode-set3") && strcmp(argv[1], "mailbox") && strcmp(argv[1], "flashid") && strcmp(argv[1], "code") && strcmp(argv[1], "nand-parameter") && strcmp(argv[1], "nand-page0") && strcmp(argv[1], "power-identify") && strcmp(argv[1], "power-current") && strcmp(argv[1], "apst-current") && strcmp(argv[1], "llf-debug") && strcmp(argv[1], "llf-marker") && strcmp(argv[1], "llf-marker-full") && strcmp(argv[1], "llf-product-tag") && strcmp(argv[1], "llf-tag-restore") && strcmp(argv[1], "erase-snapshot"))) return 2;
    char path[64] = {0};
    int found = target(path, sizeof path);
    if (found) { fprintf(stderr, "target count error %d\n", found); return 3; }
    int restore_tag = !strcmp(argv[1], "llf-tag-restore");
    int fd = open(path, restore_tag ? O_RDWR : O_RDONLY);
    if (fd < 0) { perror(path); return 4; }
    printf("{\"device\":\"%s\"}\n", path);
    fflush(stdout);
    int rc = 0;
    if (!strcmp(argv[1], "mode")) rc = run(fd, "mode", 0xfa, 1, 0xff501020, 4, 1);
    if (!strcmp(argv[1], "fwmode")) rc = run(fd, "fwmode", 0xfc, 1, 0, 0x00030000, 0);
    if (!strcmp(argv[1], "fwmode-set2")) rc = run(fd, "fwmode-set2", 0xfc, 1, 0, 0x00040002, 0);
    if (!strcmp(argv[1], "fwmode-set3")) rc = run(fd, "fwmode-set3", 0xfc, 1, 0, 0x00040003, 0);
    if (!strcmp(argv[1], "mailbox")) rc = run(fd, "mailbox", 0xfa, 128, 0, 0x00410000, 1);
    if (!strcmp(argv[1], "code")) rc = run(fd, "code", 0xfa, 128, 0xa0100000, 0x00010001, 1);
    if (!strcmp(argv[1], "nand-parameter")) rc = run(fd, "nand-parameter", 0xfa, 128, 0, 0x00810000, 1);
    if (!strcmp(argv[1], "nand-page0")) rc = run(fd, "nand-page0", 0xfa, 128, 0, 0x00800001, 1);
    if (!strcmp(argv[1], "power-identify")) rc = run(fd, "power-identify", 0x06, 1, 0, 0, 1);
    if (!strcmp(argv[1], "power-current")) rc = run(fd, "power-current", 0x0a, 2, 0, 0, 0);
    if (!strcmp(argv[1], "apst-current")) rc = run(fd, "apst-current", 0x0a, 0x0c, 0, 0, 0);
    if (!strcmp(argv[1], "llf-product-tag")) rc = run(fd, "llf-product-tag", 0xfa, 1, 0xad00bff8, 4, 1);
    if (restore_tag) {
        uint32_t value = 0;
        struct nvme_admin_cmd cmd = {.opcode = 0xfa, .addr = (uintptr_t)&value, .data_len = 4,
            .cdw10 = 1, .cdw12 = 0xad00bff8, .cdw13 = 4, .timeout_ms = 5000};
        rc = ioctl(fd, NVME_IOCTL_ADMIN_CMD, &cmd);
        if (!rc && value == 0x53424935) {
            value = 0x0626fe58;
            cmd.opcode = 0xfb;
            rc = ioctl(fd, NVME_IOCTL_ADMIN_CMD, &cmd);
        } else if (!rc && value != 0x0626fe58) {
            rc = -1;
        }
        if (!rc) {
            cmd.opcode = 0xfa;
            value = 0;
            rc = ioctl(fd, NVME_IOCTL_ADMIN_CMD, &cmd);
            if (!rc && value != 0x0626fe58) rc = -1;
        }
        printf("{\"op\":\"llf-tag-restore\",\"rc\":%d,\"value\":\"0x%08x\"}\n", rc, value);
    }
    if (!strcmp(argv[1], "llf-marker") || !strcmp(argv[1], "llf-marker-full")) {
        rc = run(fd, argv[1], 0xfa, 128, 0xa0133600, 0x00010001, 1);
        if (!rc) rc = run(fd, "llf-marker-code", 0xfa, 128, 0xa0133400, 0x00010001, 1);
    }
    if (!strcmp(argv[1], "erase-snapshot")) {
        const uint32_t addresses[] = {
            0xa0234600, 0xa0133600, 0xac00d400, 0xac00d600,
            0x80205400, 0x80206e00, 0xacf8ce00
        };
        for (size_t i = 0; !rc && i < sizeof addresses / sizeof addresses[0]; i++)
            rc = run(fd, "erase-snapshot", 0xfa, 128, addresses[i], 0x00010001, 1);
    }
    if (!strcmp(argv[1], "llf-debug")) {
        rc = run(fd, "llf-debug", 0xfa, 128, 0x80207c00, 0x00010001, 1);
        for (uint32_t a = 0xad09d000; !rc && a < 0xad0a0000; a += 512)
            rc = run(fd, "llf-debug", 0xfa, 128, a, 0x00010001, 1);
    }
    if (!strcmp(argv[1], "flashid")) {
        rc = run(fd, "flashid-request", 0xfc, 0, 0, 0x0050ffff, 0);
        if (!rc) rc = run(fd, "flashid-response", 0xfa, 128, 0, 0x00410000, 1);
    }
    close(fd);
    return rc == 0 ? 0 : 5;
}
