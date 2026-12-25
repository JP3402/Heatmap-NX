# Wi-Fi Signal Heatmap & Dead-Zone Mapper (`wifi-heatmap.nro`)

A lightweight, userland Nintendo Switch homebrew application written in C (`libnx`) that turns your Switch in handheld mode into a portable Wi-Fi survey tool. Walk around your home, tap cells on an interactive room grid (or navigate with physical controls), and log burst-averaged Wi-Fi signal strength alongside local network latency, jitter, and packet-loss probes.

---

## Features

* **Interactive Room Grid (`1280x720`):** Supports `6x4`, `8x6`, and `12x8` grid presets with color-coded signal tiers and a live telemetry sidebar.
* **Dual Handheld Controls:** Full support for both capacitive touchscreen input (with touch debouncing) and Joy-Con / Pro Controller navigation.
* **Burst Signal Averaging:** Takes multi-sample signal bursts per tile to record average, minimum, and maximum signal readings without freezing the UI.
* **Local Network Latency & Jitter Probes:** Runs short-timeout non-blocking BSD socket probes against your local gateway (or a custom local IPv4 address) to measure round-trip time (RTT), jitter, and packet loss.
* **Summary Analytics & Data Export:** Automatically identifies your strongest spot, weakest dead zone, overall average signal, and average ping, with one-tap exports to JSON and CSV on your SD card.

---

## Signal Color Legend

| Tier | Signal Range (dBm) | Tile Color |
| :--- | :--- | :--- |
| **Unsampled** | N/A | Dark Slate |
| **Strong** | `>= -60 dBm` | Green |
| **Fair** | `-61` to `-70 dBm` | Yellow / Amber |
| **Weak** | `-71` to `-80 dBm` | Orange |
| **Dead Zone** | `< -80 dBm` | Red |

---

## Installation & SD Card Paths

1. Copy `wifi-heatmap.nro` to your Nintendo Switch SD card:
   ```text
   sdmc:/switch/wifi-heatmap/wifi-heatmap.nro
   ```
2. Boot into Atmosphère and launch **hbmenu** in handheld mode (Title override).
3. Open **Heatmap-NX**.

### Generated Data Files
All saved maps and exports are stored automatically in:
* `sdmc:/switch/wifi-heatmap/map_latest.json` — Saved room grid state (can be reloaded from the Setup screen).
* `sdmc:/switch/wifi-heatmap/heatmap_export.csv` — Spreadsheet-ready telemetry export with columns:
  `x,y,sampled,timestamp,rssi_avg,rssi_min,rssi_max,ping_avg_ms,ping_jitter_ms,packet_loss_pct`

---

## Controls

### Setup Screen

| Input | Action |
| :--- | :--- |
| **Touch / D-Pad** | Select grid preset (`6x4`, `8x6`, `12x8`), edit room/target IP, or load last saved map |
| **`A` / Tap Start Survey** | Begin surveying the room |

### Survey Screen

| Input | Action |
| :--- | :--- |
| **Touch Grid Cell** | Move cursor to `(gx, gy)` |
| **D-Pad / Left Stick** | Move cursor across the room grid |
| **`A` / Tap Sample** | Run a burst Wi-Fi signal sample on the selected tile |
| **`X`** | Run a local network ping/jitter probe burst on the selected tile |
| **`Y`** | Clear data from the selected tile |
| **`R`** | Open the **Summary** screen |
| **`L`** | Return to the **Setup** screen |
| **`+` (Plus)** | Save map to SD card and exit cleanly to `hbmenu` |

### Summary Screen

| Input | Action |
| :--- | :--- |
| **Touch / Buttons** | Export JSON (`map_latest.json`), Export CSV (`heatmap_export.csv`), or return to Survey |

---

## Building from Source

### Prerequisites
* [devkitPro](https://devkitpro.org) with the **`switch-dev`** package group installed (`devkitA64` and `libnx` v4.x+).
* Zero external third-party graphics or font libraries are required (renders directly to a `1280x720` `libnx` `NWindow` framebuffer).

### Compile Instructions
In your devkitPro MSYS2 terminal (with `DEVKITPRO` and `DEVKITA64` set):

```bash
git clone <your-repo-url>
cd wifi-heatmap
make
```

This produces `wifi-heatmap.nro` in the repository root. To clean build artifacts:

```bash
make clean
```

---

## Project Structure

```text
├── Makefile                # devkitA64 Switch .nro build rules
├── README.md               # Documentation, controls, and build instructions
└── source/
    ├── main.c              # libnx init/exit lifecycle, main loop, and screen state machine
    ├── app_state.h         # Core data structures (SampleReading, GridMap, AppState)
    ├── wifi_sampler.h/.c   # Burst-averaging Wi-Fi signal sampler with userland fallback
    ├── ping_worker.h/.c    # Non-blocking / short-timeout local TCP socket latency & jitter probes
    ├── grid_ui.h/.c        # 1280x720 software framebuffer renderer, bitmap text, and touch hit-testing
    └── storage.h/.c        # SD card directory creation and JSON / CSV persistence
```

---

## Known `libnx` Userland Limitations

* **Raw RSSI in dBm:** Standard Switch userland `nifm` (`nifmGetInternetConnectionStatus`) exposes connection state and coarse signal quality bars (`0–3`) rather than raw driver-level RSSI in dBm without elevated `wlan` service permissions. `wifi_sampler.c` maps userland signal quality into standard dBm ranges (and flags estimated/fallback readings cleanly) so the app runs safely as a standard `.nro` without background sysmodules.
* **ICMP Raw Sockets:** Switch userland BSD sockets (`socketInitializeDefault`) restrict raw ICMP sockets; `ping_worker.c` measures round-trip latency and jitter using short-timeout non-blocking TCP probes against the local gateway/target IP instead.
