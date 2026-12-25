#include "grid_ui.h"
#include "app_state.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* Removed unused draw_rect_outline and draw_text to satisfy -Werror=unused-function */



void grid_ui_compute_summary(const GridMap *map, MapSummaryStats *out_stats) {
    if (!out_stats) return;
    memset(out_stats, 0, sizeof(*out_stats));
    if (!map || map->width <= 0 || map->height <= 0) return;

    out_stats->total_count = map->width * map->height;
    int sum_rssi = 0;
    float sum_ping = 0.0f;
    int strongest_rssi = -999;
    int weakest_rssi = 999;

    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++) {
            int idx = grid_cell_index(map, x, y);
            const SampleReading *c = &map->cells[idx];
            if (!c->sampled) continue;

            out_stats->sampled_count++;
            sum_rssi += c->rssi_avg;

            if (c->rssi_avg < -80) {
                out_stats->dead_zone_count++;
            }

            if (!out_stats->has_strongest || c->rssi_avg > strongest_rssi) {
                strongest_rssi = c->rssi_avg;
                out_stats->strongest_x = x;
                out_stats->strongest_y = y;
                out_stats->strongest_rssi = c->rssi_avg;
                out_stats->has_strongest = true;
            }

            if (!out_stats->has_weakest || c->rssi_avg < weakest_rssi) {
                weakest_rssi = c->rssi_avg;
                out_stats->weakest_x = x;
                out_stats->weakest_y = y;
                out_stats->weakest_rssi = c->rssi_avg;
                out_stats->has_weakest = true;
            }

            if (c->ping_valid) {
                out_stats->ping_tile_count++;
                sum_ping += c->ping_avg_ms;
            }
        }
    }

    if (out_stats->sampled_count > 0) {
        out_stats->avg_rssi = (float)sum_rssi / (float)out_stats->sampled_count;
    }
    if (out_stats->ping_tile_count > 0) {
        out_stats->avg_ping_ms = sum_ping / (float)out_stats->ping_tile_count;
    }
}

uint32_t grid_ui_rssi_color(const SampleReading *cell) {
    if (!cell || !cell->sampled) {
        return COL_TILE_NONE;
    }
    int rssi = cell->rssi_avg;
    if (rssi >= -60) return COL_STRONG;
    if (rssi >= -70) return COL_FAIR;
    if (rssi >= -80) return COL_WEAK;
    return COL_DEAD;
}

