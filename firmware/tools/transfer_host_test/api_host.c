// Roda o api.c de verdade no computador, para o pish_client.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>
#include "library.h"
#include "session.h"
#include "transfer_priv.h"
void lib_random(void *buf, size_t len) { FILE *f = fopen("/dev/urandom", "rb"); fread(buf, 1, len, f); fclose(f); }
uint64_t transfer_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ULL + t.tv_nsec / 1000000; }
void transfer_note_activity(void) {}
void transfer_note_progress(const char *title, uint64_t off, uint64_t size, uint32_t bytes, uint32_t ms) { printf("  progresso %s: %llu/%llu (%u bytes em %u ms)\n", title, (unsigned long long)off, (unsigned long long)size, bytes, ms); }
void transfer_note_changed(bool added) { printf("  mudou (%s)\n", added ? "entrou" : "saiu"); }
void transfer_request_stop(void) { printf("  [pedido de encerrar o modo]\n"); }
void transfer_set_clock(const char *iso) { printf("  relógio: %s\n", iso); }
void transfer_space(uint64_t *total, uint64_t *free_bytes) { *total = 16000000000ULL; *free_bytes = 15000000000ULL; }
const char *transfer_firmware_version(void) { return "host-test"; }
const char *transfer_device_id(void) { return "7F3A"; }
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (lib_init() != LIB_OK) { printf("lib_init falhou\n"); return 1; }
    session_reset(argc > 2 ? argv[2] : "123456");
    if (api_start((uint16_t)atoi(argc > 1 ? argv[1] : "18080")) != 0) { printf("api_start falhou\n"); return 1; }
    printf("pronto\n");
    pause();
}
