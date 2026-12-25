#pragma once

#include "app_state.h"
#include <switch.h>

#ifndef COL_TILE_NONE
#define COL_TILE_NONE RGBA8_MAXALPHA(0x2A, 0x2E, 0x3B)  // Dark neutral slate
#define COL_STRONG    RGBA8_MAXALPHA(0x2E, 0x9E, 0x4A)  // Green (>= -60 dBm)
#define COL_FAIR      RGBA8_MAXALPHA(0xE6, 0xB8, 0x1E)  // Yellow / Amber (-61 to -70 dBm)
#define COL_WEAK      RGBA8_MAXALPHA(0xF0, 0x78, 0x1E)  // Orange (-71 to -80 dBm)
#define COL_DEAD      RGBA8_MAXALPHA(0xD6, 0x2E, 0x2E)  // Red (< -80 dBm)
#endif

typedef enum {
    UI_ACTION_NONE = 0,
    /* Setup actions */
    UI_ACTION_PRESET_6X4,
    UI_ACTION_PRESET_8X6,
    UI_ACTION_PRESET_12X8,
    UI_ACTION_EDIT_ROOM,
    UI_ACTION_EDIT_IP,
    UI_ACTION_LOAD_LAST,
    UI_ACTION_START_SURVEY,
    /* Survey actions */
    UI_ACTION_SELECT_CELL,
    UI_ACTION_SAMPLE_TILE,
    UI_ACTION_PING_TILE,
    UI_ACTION_CLEAR_TILE,
    UI_ACTION_OPEN_SUMMARY,
    UI_ACTION_OPEN_SETUP,
    UI_ACTION_SAVE_EXIT,
    /* Summary actions */
    UI_ACTION_EXPORT_JSON,
    UI_ACTION_EXPORT_CSV,
    UI_ACTION_BACK_TO_SURVEY
} UiHitAction;

typedef struct {
    UiHitAction action;
    int cell_x;
    int cell_y;
} UiHitResult;

typedef struct {
    int sampled_count;
    int total_count;
    bool has_strongest;
    int strongest_x;
    int strongest_y;
    int strongest_rssi;
    bool has_weakest;
    int weakest_x;
    int weakest_y;
    int weakest_rssi;
    int dead_zone_count;
    float avg_rssi;
    int ping_tile_count;
    float avg_ping_ms;
} MapSummaryStats;

/**
 * Compute aggregate summary statistics for the given GridMap.
 */
void grid_ui_compute_summary(const GridMap *map, MapSummaryStats *out_stats);

/**
 * Return RGBA8888 color for a tile based on sampled state and RSSI dBm.
 */
uint32_t grid_ui_rssi_color(const SampleReading *cell);

/**
 * Hit-test touch coordinates (1280x720 screen space) against the current screen's UI elements.
 */
UiHitResult grid_ui_hit_test(const AppState *state, uint32_t tx, uint32_t ty);

/**
 * Render the current screen into the 1280x720 RGBA8888 linear framebuffer.
 */
void grid_ui_render(Framebuffer *fb, const AppState *state);
