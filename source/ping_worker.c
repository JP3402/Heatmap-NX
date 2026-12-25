#include "ping_worker.h"

#include <fcntl.h>
#include <arpa/inet.h>
#include <errno.h>
#include <math.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <switch.h>

static bool s_socket_init = false;

bool ping_worker_init(void) {
    if (!s_socket_init) {
        Result rc = socketInitializeDefault();
        if (R_SUCCEEDED(rc)) {
            s_socket_init = true;
        }
    }
    return s_socket_init;
}

void ping_worker_exit(void) {
    if (s_socket_init) {
        socketExit();
        s_socket_init = false;
    }
}

static bool probe_single_tcp_port(const struct in_addr *addr, uint16_t port, int timeout_ms, float *out_rtt_ms) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
if (sock >= 0) {
    int flags = fcntl(sock, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    }
}

    if (sock < 0) {
        return false;
    }

    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(port);
    dst.sin_addr = *addr;

    u64 t_start = armGetSystemTick();
    int rc = connect(sock, (const struct sockaddr *)&dst, sizeof(dst));
    if (rc == 0) {
        u64 elapsed_ns = armTicksToNs(armGetSystemTick() - t_start);
        *out_rtt_ms = (float)elapsed_ns / 1000000.0f;
        close(sock);
        return true;
    }

    if (errno == ECONNREFUSED) {
        /* Immediate TCP RST from LAN host proves round-trip reachability. */
        u64 elapsed_ns = armTicksToNs(armGetSystemTick() - t_start);
        *out_rtt_ms = (float)elapsed_ns / 1000000.0f;
        close(sock);
        return true;
    }

    if (errno != EINPROGRESS && errno != EALREADY) {
        close(sock);
        return false;
    }

    struct pollfd pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.fd = sock;
    pfd.events = POLLOUT | POLLERR | POLLHUP;

    int prc = poll(&pfd, 1, timeout_ms);
    if (prc <= 0) {
        close(sock);
        return false;
    }

    int so_err = 0;
    socklen_t err_len = sizeof(so_err);
    if (getsockopt(sock, SOL_SOCKET, SO_ERROR, &so_err, &err_len) < 0) {
        close(sock);
        return false;
    }

    u64 elapsed_ns = armTicksToNs(armGetSystemTick() - t_start);
    close(sock);

    if (so_err == 0 || so_err == ECONNREFUSED) {
        *out_rtt_ms = (float)elapsed_ns / 1000000.0f;
        return true;
    }

    return false;
}

bool ping_worker_run_probe(const char *target_ip, int probe_count, PingProbeResult *out_result) {
    if (!out_result) return false;

    memset(out_result, 0, sizeof(*out_result));
    if (probe_count < 1) probe_count = 1;
    if (probe_count > 8) probe_count = 8;

    out_result->probes_sent = probe_count;
    out_result->packet_loss_pct = 100.0f;

    if (!s_socket_init || !target_ip || target_ip[0] == '\0') {
        return false;
    }

    struct in_addr addr;
    if (inet_pton(AF_INET, target_ip, &addr) != 1) {
        return false;
    }

    /* Candidate LAN ports: HTTP (80), DNS-TCP (53), HTTPS (443).
     * Lock onto the first port that yields a prompt SYN-ACK or RST on probe 0. */
    static const uint16_t candidate_ports[3] = { 80, 53, 443 };
    uint16_t active_port = candidate_ports[0];

    float rtts[8] = {0};
    int ok_count = 0;

    for (int i = 0; i < probe_count; i++) {
        float rtt_ms = 0.0f;
        bool ok = false;

        if (i == 0) {
            for (int p = 0; p < 3; p++) {
                if (probe_single_tcp_port(&addr, candidate_ports[p], 300, &rtt_ms)) {
                    active_port = candidate_ports[p];
                    ok = true;
                    break;
                }
            }
        } else {
            ok = probe_single_tcp_port(&addr, active_port, 350, &rtt_ms);
        }

        if (ok) {
            if (rtt_ms < 0.05f) rtt_ms = 0.05f;
            rtts[ok_count++] = rtt_ms;
        }

        if (i + 1 < probe_count) {
            svcSleepThread(25000000ULL); /* 25 ms spacing between probes */
        }
    }

    out_result->probes_ok = ok_count;
    out_result->packet_loss_pct = 100.0f * (float)(probe_count - ok_count) / (float)probe_count;

    if (ok_count == 0) {
        out_result->reachable = false;
        out_result->avg_ms = 0.0f;
        out_result->jitter_ms = 0.0f;
        return false;
    }

    float sum = 0.0f;
    for (int i = 0; i < ok_count; i++) {
        sum += rtts[i];
    }
    out_result->avg_ms = sum / (float)ok_count;

    if (ok_count >= 2) {
        float jitter_sum = 0.0f;
        for (int i = 1; i < ok_count; i++) {
            jitter_sum += fabsf(rtts[i] - rtts[i - 1]);
        }
        out_result->jitter_ms = jitter_sum / (float)(ok_count - 1);
    } else {
        out_result->jitter_ms = 0.0f;
    }

    out_result->reachable = true;
    return true;
}
