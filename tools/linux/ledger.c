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
    const int full = argc == 2 && !strcmp(argv[1], "full");
    if (argc != 1 && !full) return 2;
    char path[64];
    if (target(path, sizeof path)) return 3;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 4;
    printf("{\"device\":\"%s\"}\n", path);
    const uint32_t marker[] = {0xa0133c00, 0xa0134a00};
    for (unsigned pass = 0; pass < (full ? 2u : 1u); pass++) {
        for (unsigned i = 0; i < sizeof marker / sizeof *marker; i++) {
            if (run(fd,"llf-marker-full",0xfa,128,marker[i],0x00010001,1)) return 5;
        }
        for (uint32_t a = 0xacfb4000; a < 0xacfb4600; a += 512) {
            if (run(fd,"llf-marker-full",0xfa,128,a,0x00010001,1)) return 5;
        }
    }
    if (full) {
        for (uint32_t a = 0xacfb5000; a < 0xacfb7a00; a += 512) {
            if (run(fd,"llf-marker-full",0xfa,128,a,0x00010001,1)) return 7;
        }
        for (uint32_t a = 0xbfc40000; a < 0xbfc80000; a += 512) {
            if (run(fd,"llf-marker-full",0xfa,128,a,0x00010001,1)) return 8;
        }
    }
    close(fd);
    return 0;
}
