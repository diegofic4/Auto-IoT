#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define OFFLINE_ARCHIVE_CAPACITY 3600
#define OFFLINE_ARCHIVE_BATCH 4

typedef struct {
    uint64_t boot;
    uint64_t uptime_ms;
    float distance_cm;
    bool valid;
} reading_t;

typedef struct {
    const char *path;
    const char *temporary_path;
    size_t count;
    size_t buffered_count;
    reading_t buffered[OFFLINE_ARCHIVE_BATCH];
} offline_archive_t;

bool offline_archive_init(offline_archive_t *archive, const reading_t *legacy, size_t legacy_count);
bool offline_archive_add(offline_archive_t *archive, reading_t reading);
bool offline_archive_flush(offline_archive_t *archive);
bool offline_archive_acknowledge(offline_archive_t *archive, uint64_t boot, uint64_t uptime);
