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

static int load(const char *path, unsigned char *data, size_t length) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    int ok = fread(data, 1, length, f) == length && fgetc(f) == EOF;
    fclose(f);
    return ok ? 0 : -2;
}

static int save(const char *path, const unsigned char *data, size_t length) {
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return -1;
    size_t pos = 0;
    while (pos < length) {
        ssize_t n = write(fd, data + pos, length - pos);
        if (n <= 0) { close(fd); return -2; }
        pos += (size_t)n;
    }
    int synced = fsync(fd) == 0;
    int closed = close(fd) == 0;
    int ok = synced && closed;
    return ok ? 0 : -3;
}

static int command(int fd, uint8_t opcode, uint32_t cdw10, uint32_t cdw12, uint32_t cdw13, void *data, uint32_t length) {
    struct nvme_admin_cmd cmd = {0};
    cmd.opcode = opcode;
    cmd.nsid = opcode == 0xfa && cdw13 == 0x00410000 ? 1 : 0;
    cmd.addr = data ? (uint64_t)(uintptr_t)data : 0;
    cmd.data_len = length;
    cmd.cdw10 = cdw10;
    cmd.cdw12 = cdw12;
    cmd.cdw13 = cdw13;
    cmd.timeout_ms = 5000;
    int rc = ioctl(fd, NVME_IOCTL_ADMIN_CMD, &cmd);
    if (rc) fprintf(stderr, "command opcode=%02x cdw10=%08x cdw12=%08x cdw13=%08x rc=%d errno=%d\n", opcode, cdw10, cdw12, cdw13, rc, rc < 0 ? errno : 0);
    return rc;
}

static int ram(int fd, int write_mode, uint32_t address, unsigned char *data) {
    return command(fd, write_mode ? 0xfb : 0xfa, 128, address, 0x00010001, data, 512);
}

static int read_spi(int fd, unsigned char *data) {
    for (size_t i = 0; i < 262144; i += 512) {
        if (ram(fd, 0, 0xbfc40000u + (uint32_t)i, data + i)) {
            fprintf(stderr, "SPI read failed offset=%zu\n", i);
            return -1;
        }
    }
    return 0;
}

static int stage(int fd, uint32_t address, const unsigned char *source, size_t length) {
    unsigned char page[512], observed[512];
    for (size_t i = 0; i < length; i += 512) {
        memset(page, 0, sizeof page);
        size_t count = length - i < 512 ? length - i : 512;
        memcpy(page, source + i, count);
        if (ram(fd, 1, address + (uint32_t)i, page) ||
            ram(fd, 0, address + (uint32_t)i, observed) ||
            memcmp(page, observed, 512)) {
            fprintf(stderr, "stage failed address=%08x offset=%zu\n", address, i);
            return -1;
        }
    }
    return 0;
}

static int read_region(int fd, uint32_t address, unsigned char *data, size_t length) {
    for (size_t offset = 0; offset < length; offset += 512)
        if (ram(fd, 0, address + (uint32_t)offset, data + offset)) return -1;
    return 0;
}

static int read_word(int fd, uint32_t address, uint32_t *value) {
    *value = 0xfeedface;
    return command(fd, 0xfa, 1, address, 4, value, sizeof *value);
}

static int queue_ready(int fd, const char *path) {
    unsigned char state[512], queue[512];
    uint32_t pending, ring, space;
    if (ram(fd, 0, 0x80200000, state) || ram(fd, 0, 0x80202a00, queue) ||
        read_word(fd, 0xff18000c, &pending) || read_word(fd, 0xff18002c, &ring) ||
        read_word(fd, 0xff18400c, &space)) return -1;
    uint32_t count;
    memcpy(&count, queue + 0x24, sizeof count);
    printf("banks=%u queue=%u shared=%02x ring=%08x pending=%08x words_free=%u\n",
           state[0x1c5], count, state[0x1c4], ring, pending, space);
    fflush(stdout);
    if (save(path, queue, sizeof queue)) return -1;
    return count == 0 && !(state[0x1c4] & 2) && state[0x1c5] == 8 &&
           (pending & 0x7ff) == 0 && (ring & 7) <= 5 && space >= 14 ? 0 : -1;
}

int main(int argc, char **argv) {
    if (argc != 4 || (strcmp(argv[3], "stage") && strcmp(argv[3], "run"))) return 2;
    unsigned char *expected = malloc(262144), *actual = malloc(262144);
    unsigned char image[0x7600], entry[0x7600], previous[4096], ff[4096], dma[8704], marker[512];
    if (!expected || !actual) return 3;
    if (load(argv[1], expected, 262144) || load(argv[2], image, sizeof image)) return 4;
    char path[64] = {0};
    if (target(path, sizeof path)) return 5;
    int fd = open(path, O_RDWR);
    if (fd < 0) return 6;
    printf("device=%s\n", path);
    fflush(stdout);
    if (read_spi(fd, actual) || save("spi-before.bin", actual, 262144) || memcmp(actual, expected, 262144)) return 7;
    unsigned char rom[65536], live_rom[65536];
    if (load("../rom-80000000.bin", rom, sizeof rom) ||
        read_region(fd, 0x80000000, live_rom, sizeof live_rom) ||
        memcmp(rom, live_rom, sizeof rom)) return 8;
    if (queue_ready(fd, "queue-before.bin")) return 8;
    if (read_region(fd, 0x80100000, entry, sizeof entry) || save("entry-before.bin", entry, sizeof entry) ||
        read_region(fd, 0xad000000, previous, sizeof previous) || save("payload-before.bin", previous, sizeof previous) ||
        read_region(fd, 0xac000000, dma, sizeof dma) || save("dma-before.bin", dma, sizeof dma)) return 9;
    memset(ff, 0xff, sizeof ff);
    if (!strcmp(argv[3], "stage")) {
        if (stage(fd, 0xad000000, ff, sizeof ff) || stage(fd, 0x80100000, image, sizeof image)) return 10;
        puts("stage complete; no execute issued");
        close(fd);
        return 0;
    }
    if (memcmp(entry, image, sizeof entry) || memcmp(previous, ff, sizeof ff)) return 10;
    if (queue_ready(fd, "queue-staged.bin")) return 11;
    unsigned char prefill[512], response[512];
    memset(prefill, 0xa5, sizeof prefill);
    memcpy(response, prefill, sizeof response);
    puts("submit opcode=fc cdw10=00000001 cdw12=00000000 cdw13=00440003");
    fflush(stdout);
    if (command(fd, 0xfc, 1, 0, 0x00440003, NULL, 0)) return 18;
    puts("drain opcode=fa nsid=1 cdw10=00000080 cdw12=00000000 cdw13=00410000");
    fflush(stdout);
    if (command(fd, 0xfa, 128, 0, 0x00410000, response, sizeof response) ||
        save("execute-response.bin", response, sizeof response) ||
        !memcmp(response, prefill, sizeof response)) return 19;
    memcpy(marker, prefill, sizeof marker);
    if (ram(fd, 0, 0xa0100800, marker) || save("execute-marker.bin", marker, sizeof marker) ||
        !memcmp(marker, prefill, sizeof marker)) return 20;
    uint32_t words[128] = {0};
    memcpy(words, marker, sizeof words);
    if (words[0] || words[1]) return 21;
    puts("submit opcode=fc cdw10=00000001 cdw12=00000000 cdw13=0047ffff");
    fflush(stdout);
    if (command(fd, 0xfc, 1, 0, 0x0047ffff, NULL, 0)) return 12;
    for (int attempt = 0; attempt < 4; attempt++) {
        memcpy(marker, prefill, sizeof marker);
        if (ram(fd, 0, 0xa0100800, marker)) return 13;
        memcpy(words, marker, sizeof words);
        printf("marker attempt=%d entry=%08x done=%08x return=%08x\n", attempt, words[0], words[1], words[6]);
        fflush(stdout);
        if (!memcmp(marker, prefill, sizeof marker) || words[124] == 0x45434344) break;
        sleep(1);
    }
    if (save("marker.bin", marker, sizeof marker)) return 14;
    if (words[0] != 0x45434330 || words[124] != 0x45434344) return 15;
    if (read_region(fd, 0xa0101000, dma, sizeof dma) || save("dma-after.bin", dma, sizeof dma)) return 16;
    if (read_spi(fd, actual) || save("spi-after.bin", actual, 262144) || memcmp(actual, expected, 262144)) return 17;
    puts("spi_unchanged=true");
    close(fd);
    free(expected);
    free(actual);
    return 0;
}
