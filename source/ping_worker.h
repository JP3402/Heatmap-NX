#pragma once

#include <stdbool.h>

typedef struct {
    bool reachable;
    float avg_ms;
    float jitter_ms;
    float packet_loss_pct;
    int probes_sent;
    int probes_ok;
} PingProbeResult;

/**
 * Initialize BSD sockets (socketInitializeDefault).
 * Must be paired with ping_worker_exit().
 */
bool ping_worker_init(void);

/**
 * Deinitialize BSD sockets (socketExit).
 */
void ping_worker_exit(void);

/**
 * Run a short-timeout local probe burst (default 4 probes, ~350 ms timeout each)
 * against an IPv4 host (e.g. gateway IP). Uses non-blocking TCP connect timing
 * against common LAN router ports (80/443/53) because userland Switch processes
 * cannot open raw ICMP sockets without elevated permissions.
 * Handles unreachable/timed-out hosts cleanly and reports 100% packet loss.
 */
bool ping_worker_run_probe(const char *target_ip, int probe_count, PingProbeResult *out_result);
