#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define FB_WIDTH        1280
#define FB_HEIGHT       720

#define GRID_MIN_W      2
#define GRID_MAX_W      12
#define GRID_MIN_H      2
#define GRID_MAX_H      8
#define GRID_CELL_COUNT (GRID_MAX_W * GRID_MAX_H)

#define ROOM_NAME_LEN   32
#define TARGET_IP_LEN   16
#define STATUS_MSG_LEN  96

typedef enum {
    SCREEN_SETUP = 0,
    SCREEN_SURVEY = 1,
    SCREEN_SUMMARY = 2
} ScreenId;

typedef struct {
    bool sampled;
    bool is_estimated;
    bool ping_valid;
    uint64_t timestamp;
    int rssi_avg;
    int rssi_min;
    int rssi_max;
    float ping_avg_ms;
    float ping_jitter_ms;
    float packet_loss_pct;
    uint8_t sample_count;
} SampleReading;

typedef struct {
    char room_name[ROOM_NAME_LEN];
    char target_ip[TARGET_IP_LEN];
    int width;
    int height;
    SampleReading cells[GRID_CELL_COUNT];
} GridMap;

typedef struct {
    bool connected;
    bool is_wifi;
    bool is_ethernet;
    bool wireless_enabled;
    bool raw_rssi_available;
    uint32_t wifi_bars;
    int current_rssi;
    char ssid[36];
    char gateway_ip[TARGET_IP_LEN];
} WifiStatusSnapshot;

typedef struct {
    int prev_touch_count;
    bool touch_down_edge;
    uint32_t touch_x;
    uint32_t touch_y;
} TouchInputState;

typedef struct {
    ScreenId screen;
    GridMap map;
    int cursor_x;
    int cursor_y;
    int setup_preset_idx;
    int setup_focus_idx;
    int summary_focus_idx;
    TouchInputState touch;
    WifiStatusSnapshot wifi;
    char status_msg[STATUS_MSG_LEN];
    int status_timer_frames;
    bool is_sampling;
    bool has_saved_map;
    bool should_exit;
} AppState;

static inline int grid_cell_index(const GridMap *map, int x, int y) {
    if (!map || x < 0 || y < 0 || x >= map->width || y >= map->height) {
        return -1;
    }
    return y * GRID_MAX_W + x;
}
