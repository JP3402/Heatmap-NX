#include "storage.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static bool ensure_single_dir(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0) {
        return S_ISDIR(st.st_mode);
    }
    if (mkdir(path, 0777) == 0 || errno == EEXIST) {
        return true;
    }
    return false;
}

bool storage_ensure_dir(void) {
    if (!ensure_single_dir(STORAGE_BASE_DIR)) {
        return false;
    }
    return ensure_single_dir(STORAGE_APP_DIR);
}

bool storage_has_saved_map(void) {
    struct stat st;
    if (stat(STORAGE_JSON_PATH, &st) == 0) {
        return S_ISREG(st.st_mode) && st.st_size > 0;
    }
    return false;
}

static void write_json_escaped(FILE *fp, const char *s) {
    fputc('"', fp);
    if (s) {
        for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
            if (*p == '"' || *p == '\\') {
                fputc('\\', fp);
                fputc(*p, fp);
            } else if (*p >= 0x20) {
                fputc(*p, fp);
            }
        }
    }
    fputc('"', fp);
}

bool storage_save_json(const GridMap *map) {
    if (!map) return false;
    if (!storage_ensure_dir()) return false;

    FILE *fp = fopen(STORAGE_JSON_PATH, "w");
    if (!fp) return false;

    fprintf(fp, "{\n");
    fprintf(fp, "  \"room_name\": ");
    write_json_escaped(fp, map->room_name);
    fprintf(fp, ",\n");
    fprintf(fp, "  \"target_ip\": ");
    write_json_escaped(fp, map->target_ip);
    fprintf(fp, ",\n");
    fprintf(fp, "  \"width\": %d,\n", map->width);
    fprintf(fp, "  \"height\": %d,\n", map->height);
    fprintf(fp, "  \"cells\": [\n");

    int total = map->width * map->height;
    int emitted = 0;
    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++) {
            int idx = grid_cell_index(map, x, y);
            const SampleReading *c = &map->cells[idx];
            emitted++;
            fprintf(fp,
                    "    {\"x\": %d, \"y\": %d, \"sampled\": %s, \"is_estimated\": %s, \"ping_valid\": %s, "
                    "\"timestamp\": %llu, \"rssi_avg\": %d, \"rssi_min\": %d, \"rssi_max\": %d, "
                    "\"ping_avg_ms\": %.2f, \"ping_jitter_ms\": %.2f, \"packet_loss_pct\": %.1f, \"sample_count\": %u}%s\n",
                    x, y,
                    c->sampled ? "true" : "false",
                    c->is_estimated ? "true" : "false",
                    c->ping_valid ? "true" : "false",
                    (unsigned long long)c->timestamp,
                    c->rssi_avg, c->rssi_min, c->rssi_max,
                    c->ping_avg_ms, c->ping_jitter_ms, c->packet_loss_pct,
                    (unsigned int)c->sample_count,
                    (emitted < total) ? "," : "");
        }
    }

    fprintf(fp, "  ]\n}\n");
    fclose(fp);
    return true;
}

static const char *skip_ws(const char *p) {
    while (p && *p && isspace((unsigned char)*p)) p++;
    return p;
}

static bool extract_json_string(const char *start, const char *end, const char *key, char *out, size_t out_size) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *found = strstr(start, pat);
    if (!found || (end && found >= end)) return false;

    const char *p = strchr(found + strlen(pat), ':');
    if (!p || (end && p >= end)) return false;
    p = skip_ws(p + 1);
    if (*p != '"') return false;
    p++;

    size_t i = 0;
    while (*p && *p != '"' && (!end || p < end)) {
        if (*p == '\\' && p[1]) {
            p++;
        }
        if (i + 1 < out_size) {
            out[i++] = *p;
        }
        p++;
    }
    out[i] = '\0';
    return true;
}

static bool extract_json_long(const char *start, const char *end, const char *key, long long *out_val) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *found = strstr(start, pat);
    if (!found || (end && found >= end)) return false;

    const char *p = strchr(found + strlen(pat), ':');
    if (!p || (end && p >= end)) return false;
    p = skip_ws(p + 1);

    char *num_end = NULL;
    long long v = strtoll(p, &num_end, 10);
    if (num_end == p) return false;
    *out_val = v;
    return true;
}

static bool extract_json_float(const char *start, const char *end, const char *key, float *out_val) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *found = strstr(start, pat);
    if (!found || (end && found >= end)) return false;

    const char *p = strchr(found + strlen(pat), ':');
    if (!p || (end && p >= end)) return false;
    p = skip_ws(p + 1);

    char *num_end = NULL;
    float v = strtof(p, &num_end);
    if (num_end == p) return false;
    *out_val = v;
    return true;
}

static bool extract_json_bool(const char *start, const char *end, const char *key, bool *out_val) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *found = strstr(start, pat);
    if (!found || (end && found >= end)) return false;

    const char *p = strchr(found + strlen(pat), ':');
    if (!p || (end && p >= end)) return false;
    p = skip_ws(p + 1);

    if (strncmp(p, "true", 4) == 0) {
        *out_val = true;
        return true;
    }
    if (strncmp(p, "false", 5) == 0) {
        *out_val = false;
        return true;
    }
    return false;
}

bool storage_load_json(GridMap *out_map) {
    if (!out_map) return false;

    FILE *fp = fopen(STORAGE_JSON_PATH, "rb");
    if (!fp) return false;

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    long fsize = ftell(fp);
    if (fsize <= 0 || fsize > 262144) {
        fclose(fp);
        return false;
    }
    rewind(fp);

    char *buf = (char *)malloc((size_t)fsize + 1);
    if (!buf) {
        fclose(fp);
        return false;
    }

    size_t nread = fread(buf, 1, (size_t)fsize, fp);
    fclose(fp);
    buf[nread] = '\0';

    GridMap loaded;
    memset(&loaded, 0, sizeof(loaded));
    snprintf(loaded.room_name, sizeof(loaded.room_name), "%s", "Home Survey");
    snprintf(loaded.target_ip, sizeof(loaded.target_ip), "%s", "192.168.1.1");

    const char *cells_key = strstr(buf, "\"cells\"");
    const char *hdr_end = cells_key ? cells_key : (buf + nread);

    extract_json_string(buf, hdr_end, "room_name", loaded.room_name, sizeof(loaded.room_name));
    extract_json_string(buf, hdr_end, "target_ip", loaded.target_ip, sizeof(loaded.target_ip));

    long long w = 0, h = 0;
    if (!extract_json_long(buf, hdr_end, "width", &w) ||
        !extract_json_long(buf, hdr_end, "height", &h)) {
        free(buf);
        return false;
    }

    if (w < GRID_MIN_W || w > GRID_MAX_W || h < GRID_MIN_H || h > GRID_MAX_H) {
        free(buf);
        return false;
    }
    loaded.width = (int)w;
    loaded.height = (int)h;

    if (cells_key) {
        const char *arr = strchr(cells_key, '[');
        if (arr) {
            const char *p = arr + 1;
            while (*p) {
                const char *obj_start = strchr(p, '{');
                if (!obj_start) break;
                const char *obj_end = strchr(obj_start, '}');
                if (!obj_end) break;

                long long cx = -1, cy = -1;
                if (extract_json_long(obj_start, obj_end, "x", &cx) &&
                    extract_json_long(obj_start, obj_end, "y", &cy)) {
                    int idx = grid_cell_index(&loaded, (int)cx, (int)cy);
                    if (idx >= 0) {
                        SampleReading *cell = &loaded.cells[idx];
                        extract_json_bool(obj_start, obj_end, "sampled", &cell->sampled);
                        extract_json_bool(obj_start, obj_end, "is_estimated", &cell->is_estimated);
                        extract_json_bool(obj_start, obj_end, "ping_valid", &cell->ping_valid);

                        long long ts = 0, r_avg = 0, r_min = 0, r_max = 0, sc = 0;
                        if (extract_json_long(obj_start, obj_end, "timestamp", &ts) && ts >= 0) {
                            cell->timestamp = (uint64_t)ts;
                        }
                        if (extract_json_long(obj_start, obj_end, "rssi_avg", &r_avg)) {
                            cell->rssi_avg = (int)r_avg;
                        }
                        if (extract_json_long(obj_start, obj_end, "rssi_min", &r_min)) {
                            cell->rssi_min = (int)r_min;
                        }
                        if (extract_json_long(obj_start, obj_end, "rssi_max", &r_max)) {
                            cell->rssi_max = (int)r_max;
                        }
                        if (extract_json_long(obj_start, obj_end, "sample_count", &sc) && sc >= 0 && sc <= 255) {
                            cell->sample_count = (uint8_t)sc;
                        }
                        extract_json_float(obj_start, obj_end, "ping_avg_ms", &cell->ping_avg_ms);
                        extract_json_float(obj_start, obj_end, "ping_jitter_ms", &cell->ping_jitter_ms);
                        extract_json_float(obj_start, obj_end, "packet_loss_pct", &cell->packet_loss_pct);
                    }
                }

                p = obj_end + 1;
            }
        }
    }

    free(buf);
    *out_map = loaded;
    return true;
}

bool storage_export_csv(const GridMap *map) {
    if (!map) return false;
    if (!storage_ensure_dir()) return false;

    FILE *fp = fopen(STORAGE_CSV_PATH, "w");
    if (!fp) return false;

    fprintf(fp, "x,y,sampled,timestamp,rssi_avg,rssi_min,rssi_max,ping_avg_ms,ping_jitter_ms,packet_loss_pct\n");

    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++) {
            int idx = grid_cell_index(map, x, y);
            const SampleReading *c = &map->cells[idx];
            fprintf(fp, "%d,%d,%d,%llu,%d,%d,%d,%.2f,%.2f,%.1f\n",
                    x, y,
                    c->sampled ? 1 : 0,
                    (unsigned long long)c->timestamp,
                    c->rssi_avg,
                    c->rssi_min,
                    c->rssi_max,
                    c->ping_avg_ms,
                    c->ping_jitter_ms,
                    c->packet_loss_pct);
        }
    }

    fclose(fp);
    return true;
}

