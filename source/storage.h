#pragma once

#include "app_state.h"

#define STORAGE_BASE_DIR    "sdmc:/switch"
#define STORAGE_APP_DIR     "sdmc:/switch/wifi-heatmap"
#define STORAGE_JSON_PATH   "sdmc:/switch/wifi-heatmap/map_latest.json"
#define STORAGE_CSV_PATH    "sdmc:/switch/wifi-heatmap/heatmap_export.csv"

/**
 * Ensure sdmc:/switch/wifi-heatmap/ exists.
 */
bool storage_ensure_dir(void);

/**
 * Check whether map_latest.json exists on SD.
 */
bool storage_has_saved_map(void);

/**
 * Save GridMap to sdmc:/switch/wifi-heatmap/map_latest.json.
 */
bool storage_save_json(const GridMap *map);

/**
 * Load GridMap from sdmc:/switch/wifi-heatmap/map_latest.json.
 */
bool storage_load_json(GridMap *out_map);

/**
 * Export GridMap to sdmc:/switch/wifi-heatmap/heatmap_export.csv.
 */
bool storage_export_csv(const GridMap *map);
