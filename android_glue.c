#include "host/process.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/mman.h>

int host_executable_path(char *path, uint32_t size) {
    if (!path || size < 2) return 0;
    ssize_t n = readlink("/proc/self/exe", path, size - 1);
    if (n <= 0 || (uint32_t)n >= size) return 0;
    path[n] = '\0';
    return 1;
}

int host_thread_cpu_time(uint64_t *user_ns, uint64_t *kernel_ns) {
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) return 0;
    if (user_ns) *user_ns = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
    if (kernel_ns) *kernel_ns = 0;
    return 1;
}

int host_thread_cpu_time_of(pthread_t thread, uint64_t *user_ns, uint64_t *kernel_ns) {
    clockid_t cid;
    struct timespec ts;
    if (pthread_getcpuclockid(thread, &cid) != 0) return 0;
    if (clock_gettime(cid, &ts) != 0) return 0;
    if (user_ns) *user_ns = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
    if (kernel_ns) *kernel_ns = 0;
    return 1;
}

int host_core_ticks(uint64_t *busy, uint64_t *total, int max) {
    (void)busy; (void)total; (void)max;
    return 0;
}

int host_next_mapping(uint64_t *address, uint64_t *size, int *protection) {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[512];
    int found = 0;
    while (fgets(line, sizeof line, f)) {
        unsigned long long start = 0, end = 0;
        char perms[8] = {0};
        if (sscanf(line, "%llx-%llx %4s", &start, &end, perms) == 3 && end > *address) {
            *address = (uint64_t)start;
            *size = (uint64_t)(end - start);
            int p = PROT_NONE;
            if (perms[0] == 'r') p |= PROT_READ;
            if (perms <inline-citation-chip>1</inline-citation-chip> == 'w') p |= PROT_WRITE;
            if (perms[2] == 'x') p |= PROT_EXEC;
            *protection = p;
            found = 1;
            break;
        }
    }
    fclose(f);
    return found;
}

int host_run_shell(const char *command) {
    (void)command;
    return -1;
}

void gamepad_start(void) {}
