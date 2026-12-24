#pragma once

#include "app_state.h"

/**
 * Initialize Wi-Fi sampling services (nifm:u and optional wlan:inf on HOS < 15.0.0).
 * Must be paired with wifi_sampler_exit().
 */
bool wifi_sampler_init(void);

/**
 * Deinitialize Wi-Fi sampling services.
 */
void wifi_sampler_exit(void);

/**
 * Refresh lightweight Wi-Fi connection status, SSID, gateway IP, and instantaneous RSSI.
 */
void wifi_sampler_poll_status(WifiStatusSnapshot *out_status);

/**
 * Perform a burst of `burst_count` (clamped 1..5) Wi-Fi signal readings spaced briefly apart,
 * computing average/min/max RSSI (or estimated dBm from nifm bar strength if raw RSSI is unavailable).
 * Returns true if a valid Wi-Fi reading was obtained, false if disconnected/unavailable.
 */
bool wifi_sampler_sample_burst(int burst_count, SampleReading *out_reading, WifiStatusSnapshot *out_status);
