#include "offline_archive.h"

#include <errno.h>
#include <sys/stat.h>

_Static_assert(sizeof(reading_t) == 24, "El formato del archivo usa registros de 24 bytes");

static bool replace_archive(offline_archive_t *archive, FILE *original, size_t remaining,
                            const reading_t *legacy, size_t legacy_count)
{
    FILE *output = fopen(archive->temporary_path, "wb");
    if (!output) {
        if (original) fclose(original);
        return false;
    }

    bool success = legacy_count == 0 ||
        fwrite(legacy, sizeof(reading_t), legacy_count, output) == legacy_count;
    reading_t batch[16];
    while (success && remaining > 0) {
        size_t count = remaining < 16 ? remaining : 16;
        success = fread(batch, sizeof(reading_t), count, original) == count &&
                  fwrite(batch, sizeof(reading_t), count, output) == count;
        remaining -= count;
    }
    if (fclose(output) != 0) success = false;
    if (original && fclose(original) != 0) success = false;
    return success && rename(archive->temporary_path, archive->path) == 0;
}

bool offline_archive_init(offline_archive_t *archive, const reading_t *legacy, size_t legacy_count)
{
    struct stat info;
    if (stat(archive->path, &info) == 0) {
        archive->count = (size_t)info.st_size / sizeof(reading_t);
        return info.st_size >= 0 && archive->count <= OFFLINE_ARCHIVE_CAPACITY;
    }
    if (errno != ENOENT || legacy_count > OFFLINE_ARCHIVE_CAPACITY) return false;
    if (!replace_archive(archive, NULL, 0, legacy, legacy_count)) return false;
    archive->count = legacy_count;
    return true;
}

bool offline_archive_flush(offline_archive_t *archive)
{
    if (archive->buffered_count == 0) return true;
    FILE *output = fopen(archive->path, "r+b");
    if (!output) return false;
    // La posición fija permite reintentar un bloque incompleto sin duplicarlo.
    bool success = fseek(output, (long)(archive->count * sizeof(reading_t)), SEEK_SET) == 0 &&
        fwrite(archive->buffered, sizeof(reading_t), archive->buffered_count, output) ==
            archive->buffered_count;
    if (fclose(output) != 0) success = false;
    if (success) {
        archive->count += archive->buffered_count;
        archive->buffered_count = 0;
    }
    return success;
}

bool offline_archive_add(offline_archive_t *archive, reading_t reading)
{
    if (archive->count + archive->buffered_count >= OFFLINE_ARCHIVE_CAPACITY) return false;
    if (archive->buffered_count == OFFLINE_ARCHIVE_BATCH && !offline_archive_flush(archive)) {
        return false;
    }
    archive->buffered[archive->buffered_count++] = reading;
    bool batch_ready = archive->buffered_count == OFFLINE_ARCHIVE_BATCH ||
        archive->count + archive->buffered_count == OFFLINE_ARCHIVE_CAPACITY;
    return !batch_ready || offline_archive_flush(archive);
}

bool offline_archive_acknowledge(offline_archive_t *archive, uint64_t boot, uint64_t uptime)
{
    if (archive->count == 0) return true;
    FILE *input = fopen(archive->path, "rb");
    if (!input) return false;

    for (size_t i = 0; i < archive->count; i++) {
        reading_t reading;
        if (fread(&reading, sizeof(reading), 1, input) != 1) {
            fclose(input);
            return false;
        }
        if (reading.boot == boot && reading.uptime_ms == uptime) {
            size_t remaining = archive->count - i - 1;
            if (!replace_archive(archive, input, remaining, NULL, 0)) return false;
            archive->count = remaining;
            return true;
        }
    }

    // Un ACK cuyo prefijo ya se retiró es idempotente.
    return fclose(input) == 0;
}
