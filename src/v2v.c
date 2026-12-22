#include "ev.h"
#include <arpa/inet.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
// Created before fork. The nearby simulator and verifier share this run's key.
static unsigned char key[32];
void key_init(void) {
    if (RAND_bytes(key, sizeof key) != 1) {
        fprintf(stderr, "Key generation failed\n");
        exit(1);
    }
}
static bool sign_report(unsigned char *p, unsigned char *mac) {
    unsigned int len = 0;
    return HMAC(EVP_sha256(), key, sizeof key, p, 32, mac, &len) && len == 32;
}
void send_reports(int fd, int t) {
    for (int i = 0; i < cfg.n; i++) {
        Event *e = &cfg.events[i];
        if (e->t != t)
            continue;
        if (e->kind == WIRE && send(fd, e->a[0] ? "BRAKE" : "OTHER", 5, 0) != 5)
            _exit(2);
        if (e->kind != REPORT)
            continue;
        int *a = e->a;
        uint32_t fields[] = {a[0], a[1], a[2], 8 * a[3] + a[4], a[5], a[6], a[7], a[8]};
        for (int j = 0; j < 8; j++)
            fields[j] = htonl(fields[j]);
        unsigned char p[64];
        memcpy(p, fields, 32);
        if (!sign_report(p, p + 32))
            _exit(2);
        if (!a[9])
            p[32] ^= 1;
        if (send(fd, p, sizeof p, 0) != sizeof p)
            _exit(2);
    }
}
static const char *evaluate(Car *v, unsigned char *p) {
    unsigned char mac[32];
    if (!sign_report(p, mac) || CRYPTO_memcmp(mac, p + 32, 32)) {
        note(v, "Report authentication failed");
        return "UNVERIFIED";
    }
    uint32_t f[8];
    memcpy(f, p, 32);
    for (int i = 0; i < 8; i++)
        f[i] = ntohl(f[i]);
    Report r = {(int)f[0], (int)f[1], (int)f[2],     (int)f[3],
                (int)f[4], (int)f[5], (int32_t)f[6], (int)f[7]};
    // Wire order is ID, sender, type, cell, severity, timestamp, expiry, sequence.
    if (r.sender != 1) {
        note(v, "Sender %d not authorized", r.sender);
        return "REJECTED";
    }
    if (r.id <= 0 || r.cell < 0 || r.cell >= 64 || r.type < 1 || r.type > 3 || r.severity < 1 ||
        r.severity > 3 || r.stamp > v->t || r.end <= r.stamp)
        return "REJECTED";
    if (r.end <= v->t || r.stamp < v->t - 5)
        return "EXPIRED";
    for (int i = 0; i < v->nseen; i++)
        if (v->seen[i] == r.id)
            return "DUPLICATE";
    if (r.seq <= v->seq || v->nseen >= MAX_EVENTS) {
        note(v, "Invalid sequence %d after %d", r.seq, v->seq);
        return "REJECTED";
    }
    v->seq = r.seq;
    v->seen[v->nseen++] = r.id;
    if (!on_route(v, r.cell))
        return "IRRELEVANT";
    if (r.type == 3 && r.cell == v->route[0] && (v->uncertain || v->fused > 50 || v->fused <= 0)) {
        note(v, "Nearby obstruction lacks local confirmation");
        return "UNVERIFIED";
    }
    v->hazards[r.cell] = r;
    v->cost[r.cell] = r.type != 1 && r.severity == 3 ? -1 : 4 * r.severity;
    note(v, "Hazard %s %d/%d severity %d",
         r.type == 1   ? "pothole"
         : r.type == 2 ? "water"
                       : "obstruction",
         r.cell / 8, r.cell % 8, r.severity);
    plan(v);
    return "ACCEPTED";
}
void verify(Car *v, unsigned char *b, int n) {
    const char *status = "REJECTED";
    if (n == 5 && !memcmp(b, "BRAKE", 5)) {
        v->until = v->t + 5;
        status = "BRAKE";
    } else if (v->advanced && n == 64)
        status = evaluate(v, b);
    if (strcmp(status, "ACCEPTED") && strcmp(status, "BRAKE") && strcmp(status, "IRRELEVANT")) {
        v->security++;
        trigger(v, "UDP");
    }
    v->last_udp = v->t;
    strcpy(v->status, status);
    note(v, "UDP %s", status);
}
void expire(Car *v) {
    for (int i = 0; i < 64; i++)
        if (v->hazards[i].id && v->t >= v->hazards[i].end) {
            note(v, "Expired hazard %d", v->hazards[i].id);
            v->hazards[i] = (Report){0};
            v->cost[i] = 0;
            plan(v);
        }
}
