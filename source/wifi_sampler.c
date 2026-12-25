#include "wifi_sampler.h"

#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#ifndef INET_ADDRSTRLEN
#define INET_ADDRSTRLEN 16
#endif
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <switch.h>

static bool s_nifm_init = false;
static bool s_wlaninf_init = false;

static int map_bars_to_estimated_dbm(u32 bars) {
    switch (bars) {
        case 3:  return -48;
        case 2:  return -63;
        case 1:  return -75;
        default: return -85;
    }
}

static int clamp_rssi(int rssi) {
    if (rssi > -20) return -20;
    if (rssi < -100) return -100;
    return rssi;
}

static uint64_t get_current_timestamp(void) {
    u64 ts = 0;
    if (R_SUCCEEDED(timeGetCurrentTime(TimeType_Default, &ts)) && ts > 0) {
        return (uint64_t)ts;
    }
    time_t now = time(NULL);
    return (now > 0) ? (uint64_t)now : 0ULL;
}

bool wifi_sampler_init(void) {
    if (!s_nifm_init) {
        Result rc = nifmInitialize(NifmServiceType_User);
        if (R_SUCCEEDED(rc)) {
            s_nifm_init = true;
        }
    }

    /* wlan:inf is documented in libnx for HOS [1.0.0-14.1.2].
     * On newer firmwares (15.0.0+), skip or gracefully tolerate failure and
     * fall back to nifmGetInternetConnectionStatus() bar-level mapping. */
    if (!s_wlaninf_init && hosversionBefore(15, 0, 0)) {
        Result rc = wlaninfInitialize();
        if (R_SUCCEEDED(rc)) {
            s_wlaninf_init = true;
        }
    }

    return s_nifm_init;
}

void wifi_sampler_exit(void) {
    if (s_wlaninf_init) {
        wlaninfExit();
        s_wlaninf_init = false;
    }
    if (s_nifm_init) {
        nifmExit();
        s_nifm_init = false;
    }
}

void wifi_sampler_poll_status(WifiStatusSnapshot *out_status) {
    if (!out_status) return;

    memset(out_status, 0, sizeof(*out_status));
    snprintf(out_status->gateway_ip, sizeof(out_status->gateway_ip), "%s", "192.168.1.1");
    snprintf(out_status->ssid, sizeof(out_status->ssid), "%s", "Not Connected");

    if (!s_nifm_init) {
        return;
    }

    bool wireless_on = false;
    if (R_SUCCEEDED(nifmIsWirelessCommunicationEnabled(&wireless_on))) {
        out_status->wireless_enabled = wireless_on;
    }

    NifmInternetConnectionType conn_type = 0;
    u32 wifi_bars = 0;
    NifmInternetConnectionStatus conn_status = 0;
    Result rc = nifmGetInternetConnectionStatus(&conn_type, &wifi_bars, &conn_status);

    if (R_SUCCEEDED(rc)) {
        out_status->wifi_bars = (wifi_bars > 3) ? 3 : wifi_bars;
        out_status->is_wifi = (conn_type == NifmInternetConnectionType_WiFi);
        out_status->is_ethernet = (conn_type == NifmInternetConnectionType_Ethernet);
        out_status->connected = (conn_status == NifmInternetConnectionStatus_Connected);
    }

    if (out_status->connected || (R_SUCCEEDED(rc) && out_status->is_wifi)) {
        u32 ip = 0, mask = 0, gw = 0, dns1 = 0, dns2 = 0;
        if (R_SUCCEEDED(nifmGetCurrentIpConfigInfo(&ip, &mask, &gw, &dns1, &dns2)) && gw != 0) {
            struct in_addr gw_addr;
            gw_addr.s_addr = gw;
            char buf[INET_ADDRSTRLEN] = {0};
            if (inet_ntop(AF_INET, &gw_addr, buf, sizeof(buf)) != NULL) {
                snprintf(out_status->gateway_ip, sizeof(out_status->gateway_ip), "%s", buf);
            }
        }
    }

    if (out_status->is_wifi) {
        NifmNetworkProfileData profile;
        memset(&profile, 0, sizeof(profile));
        if (R_SUCCEEDED(nifmGetCurrentNetworkProfile(&profile))) {
            if (profile.wireless_setting_data.ssid[0] != '\0') {
                snprintf(out_status->ssid, sizeof(out_status->ssid), "%.35s", profile.wireless_setting_data.ssid);
            } else if (profile.network_name[0] != '\0') {
                snprintf(out_status->ssid, sizeof(out_status->ssid), "%.35s", profile.network_name);
            }
        } else {
            snprintf(out_status->ssid, sizeof(out_status->ssid), "%s", "Wi-Fi Network");
        }

        bool got_raw = false;
        if (s_wlaninf_init) {
            WlanInfState wstate = WlanInfState_NotConnected;
            s32 raw_rssi = 0;
            if (R_SUCCEEDED(wlaninfGetState(&wstate)) &&
                wstate == WlanInfState_Connected &&
                R_SUCCEEDED(wlaninfGetRSSI(&raw_rssi))) {
                out_status->raw_rssi_available = true;
                out_status->current_rssi = clamp_rssi((int)raw_rssi);
                got_raw = true;
            }
        }

        if (!got_raw) {
            out_status->raw_rssi_available = false;
            out_status->current_rssi = map_bars_to_estimated_dbm(out_status->wifi_bars);
        }
    } else if (out_status->is_ethernet) {
        snprintf(out_status->ssid, sizeof(out_status->ssid), "%s", "Ethernet (Wired)");
    } else if (!out_status->wireless_enabled) {
        snprintf(out_status->ssid, sizeof(out_status->ssid), "%s", "Airplane / Wi-Fi Off");
    }
}

bool wifi_sampler_sample_burst(int burst_count, SampleReading *out_reading, WifiStatusSnapshot *out_status) {
    if (!out_reading) return false;

    if (burst_count < 1) burst_count = 1;
    if (burst_count > 5) burst_count = 5;

    WifiStatusSnapshot snap;
    wifi_sampler_poll_status(&snap);
    if (out_status) {
        *out_status = snap;
    }

    if (!snap.is_wifi || !snap.connected) {
        return false;
    }

    int sum = 0;
    int min_rssi = 0;
    int max_rssi = -200;
    int valid_count = 0;
    bool any_estimated = false;

    for (int i = 0; i < burst_count; i++) {
        WifiStatusSnapshot iter_snap;
        if (i == 0) {
            iter_snap = snap;
        } else {
            svcSleepThread(55000000ULL); /* 55 ms between burst reads */
            wifi_sampler_poll_status(&iter_snap);
            if (out_status) {
                *out_status = iter_snap;
            }
        }

        if (!iter_snap.is_wifi || !iter_snap.connected) {
            continue;
        }

        int val = iter_snap.current_rssi;
        if (!iter_snap.raw_rssi_available) {
            any_estimated = true;
        }

        if (valid_count == 0) {
            min_rssi = val;
            max_rssi = val;
        } else {
            if (val < min_rssi) min_rssi = val;
            if (val > max_rssi) max_rssi = val;
        }

        sum += val;
        valid_count++;
    }

    if (valid_count == 0) {
        return false;
    }

    int avg = (sum >= 0) ? ((sum + valid_count / 2) / valid_count)
                         : ((sum - valid_count / 2) / valid_count);

    memset(out_reading, 0, sizeof(*out_reading));
    out_reading->sampled = true;
    out_reading->is_estimated = any_estimated;
    out_reading->ping_valid = false;
    out_reading->timestamp = get_current_timestamp();
    out_reading->rssi_avg = avg;
    out_reading->rssi_min = min_rssi;
    out_reading->rssi_max = max_rssi;
    out_reading->sample_count = (uint8_t)valid_count;

    return true;
}

