#include "host/process.h"
#include "host/tls.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/mman.h>

// ---- host/process.h ----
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
            if (*(perms + 0) == 'r') p |= PROT_READ;
            if (*(perms + 1) == 'w') p |= PROT_WRITE;
            if (*(perms + 2) == 'x') p |= PROT_EXEC;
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

// ---- host/tls.h (offline stubs) ----
HostTls *host_tls_client_new(const char *server_name) { (void)server_name; return NULL; }
void host_tls_free(HostTls *tls) { (void)tls; }
void host_tls_feed(HostTls *tls, const uint8_t *bytes, size_t size) { (void)tls; (void)bytes; (void)size; }
HostTlsResult host_tls_handshake(HostTls *tls) { (void)tls; return HOST_TLS_FAILED; }
HostTlsResult host_tls_write(HostTls *tls, const void *data, size_t size, size_t *written) {
    (void)tls; (void)data; (void)size; if (written) *written = 0; return HOST_TLS_FAILED;
}
HostTlsResult host_tls_read(HostTls *tls, void *data, size_t size, size_t *got) {
    (void)tls; (void)data; (void)size; if (got) *got = 0; return HOST_TLS_FAILED;
}
void host_tls_close(HostTls *tls) { (void)tls; }
const uint8_t *host_tls_output(HostTls *tls, size_t *size) { (void)tls; if (size) *size = 0; return NULL; }
void host_tls_output_clear(HostTls *tls) { (void)tls; }
int host_tls_error_code(HostTls *tls) { (void)tls; return -1; }
int host_tls_version(HostTls *tls) { (void)tls; return 0; }
uint32_t host_tls_cipher(HostTls *tls) { (void)tls; return 0; }

// ---- Gamepad (will wire to SDL3 Gamepad next) ----
void gamepad_start(void) {}
int gamepad_connected(int user) { (void)user; return 0; }
int gamepad_state(int user, uint8_t out[16], int guide) { (void)user; (void)out; (void)guide; return 0; }
int gamepad_rumble(int user, uint16_t left, uint16_t right) { (void)user; (void)left; (void)right; return 0; }
void gamepad_battery(int user, uint8_t *type, uint8_t *level) { (void)user; if (type) *type = 0; if (level) *level = 0; }

// ---- GPU capture debug stub ----
void rt_gpu_capture_frame(void) {}
