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
#include <time.h>
#include <unistd.h>

static int native_exact;
static int native_cdw10_401;
static int native_response_nsid1;
static int native_auto512;
static int native_preflight;

static int target(char *path, size_t size) {
    DIR *dir = opendir("/sys/class/nvme");
    if (!dir) return 0;
    unsigned matches = 0;
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        if (strncmp(entry->d_name, "nvme", 4)) continue;
        char vendor_path[512], device_path[512];
        if (snprintf(vendor_path, sizeof vendor_path, "/sys/class/nvme/%s/device/vendor", entry->d_name) >= (int)sizeof vendor_path ||
            snprintf(device_path, sizeof device_path, "/sys/class/nvme/%s/device/device", entry->d_name) >= (int)sizeof device_path) continue;
        FILE *vendor_file = fopen(vendor_path, "r");
        FILE *device_file = fopen(device_path, "r");
        unsigned vendor = 0, device = 0;
        int valid = vendor_file && device_file && fscanf(vendor_file, "%x", &vendor) == 1 &&
                    fscanf(device_file, "%x", &device) == 1;
        if (vendor_file) fclose(vendor_file);
        if (device_file) fclose(device_file);
        if (!valid || vendor != 0x10ec || device != 0x5765) continue;
        if (snprintf(path, size, "/dev/%s", entry->d_name) >= (int)size) { closedir(dir); return 0; }
        matches++;
    }
    closedir(dir);
    return matches == 1;
}

static void recovery_delay(unsigned ms) {
    struct timespec delay = { .tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000L };
    nanosleep(&delay, NULL);
}

static int replay_command(int fd, unsigned char opcode, uint32_t words, uint32_t address,
                          uint32_t selector, int direction, unsigned char *data, unsigned length) {
    struct nvme_admin_cmd command = {0};
    command.opcode = opcode;
    command.nsid = native_response_nsid1 && opcode == 0xfa && selector == 0x00410000 ? 1 : 0;
    command.addr = data ? (uint64_t)(uintptr_t)data : 0;
    command.data_len = length;
    command.cdw10 = native_exact && opcode == 0xfc &&
                    (selector == 0x00440003 || selector == 0x0047ffff ||
                     selector == 0x00460000) ?
                    native_cdw10_401 ? 0x401 : 1 :
                    opcode == 0xfc && selector == 0x00460000 ? 1 : words;
    command.cdw12 = address;
    command.cdw13 = selector;
    command.timeout_ms = 10000;
    int rc = ioctl(fd, NVME_IOCTL_ADMIN_CMD, &command);
    printf("command opcode=%02x cdw10=%08x cdw12=%08x cdw13=%08x direction=%d length=%u rc=%d errno=%d\n",
           opcode, command.cdw10, address, selector, direction, length, rc, rc < 0 ? errno : 0);
    fflush(stdout);
    return rc == 0;
}

static int interleave_mode;
static int stop_at_state5;
static int prestage_headers;

static int native_probe_only = 1;
static int phase;

#include "pi_recovery_sequence.h"

static int matches_region(int fd, uint32_t base, size_t size, const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    unsigned char actual[512], expected[512];
    int ok = 1;
    for (size_t offset = 0; offset < size && ok; offset += sizeof actual) {
        memset(actual, 0xa5, sizeof actual);
        ok = fread(expected, 1, sizeof expected, file) == sizeof expected &&
             recovery_ram(fd, 0, base + offset, actual, sizeof actual) &&
             !memcmp(actual, expected, sizeof actual);
    }
    if (ok) ok = fgetc(file) == EOF;
    if (fclose(file)) ok = 0;
    return ok;
}

static int idle(int fd) {
    for (unsigned sample = 0; sample < 2; sample++) {
        unsigned char info[512], queue[512];
        uint32_t count, pending, space;
        if (!recovery_ram(fd, 0, 0x80200000, info, sizeof info) ||
            !recovery_ram(fd, 0, 0x80202a00, queue, sizeof queue) ||
            !recovery_ram(fd, 0, 0xff18000c, (unsigned char *)&pending, 4) ||
            !recovery_ram(fd, 0, 0xff18400c, (unsigned char *)&space, 4)) return 0;
        memcpy(&count, queue + 0x24, sizeof count);
        printf("preflight banks=%u queue=%u shared=%02x pending=%08x free=%u\n",
               info[0x1c5], count, info[0x1c4], pending, space);
        if (info[0x1c5] != 8 || count || (info[0x1c4] & 2) ||
            (pending & 0x7ff) || space < 14) return 0;
    }
    return 1;
}

int main(int argc,char **argv){
 if(argc!=4)return 2;
 if (!strcmp(argv[3],"stage")) phase=1;
 else if (!strcmp(argv[3],"execute")) phase=2;
 else return 2;
 char device[64]={0},backup_path[4096],response_path[4096];
 if(!target(device,sizeof device))return 3;
 if(snprintf(backup_path,sizeof backup_path,"%s/ram-before.bin",argv[2])>=(int)sizeof backup_path||snprintf(response_path,sizeof response_path,"%s/responses.bin",argv[2])>=(int)sizeof response_path)return 4;
 int fd=open(device,O_RDWR);if(fd<0)return 5;
 if(!matches_region(fd,0xbfc40000,262144,"spi-expected.bin") ||
    !matches_region(fd,0x80000000,65536,"rom-80000000.bin") || !idle(fd)){
    fprintf(stderr,"Controller baseline mismatch. No initialization issued.\n");
    close(fd);
    return 8;
 }
 FILE *backup=fopen(backup_path,"wbx"),*responses=fopen(response_path,"wbx");if(!backup||!responses)return 6;
 printf("target=%s phase=%s\n",device,argv[3]);fflush(stdout);
 int ok=recovery_from_directory(fd,argv[1],backup,responses,RECOVERY_IN_INIT);
 if(fclose(backup)||fclose(responses)||close(fd))ok=0;
 printf("stock_init_submitted=%s\n",ok?"true":"false");return ok?0:7;
}
