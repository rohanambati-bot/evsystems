#include "ev.h"
// Fixed 12-byte pipe record. Bytes 3..10 are zero padded, byte 11 is XOR.
static uint8_t check(uint8_t *p) {
    uint8_t sum = 0;
    for (int i = 0; i < 3 + p[2]; i++)
        sum ^= p[i];
    return sum;
}
static void emit(int fd, uint16_t id, int n, int a, int b, int c, bool bad) {
    uint8_t p[12] = {id >> 8, id, n};
    if (n == 6) {
        int vals[] = {a, b, c};
        for (int j = 0; j < 3; j++) {
            uint16_t x = vals[j];
            p[3 + 2 * j] = x >> 8;
            p[4 + 2 * j] = x;
        }
    } else {
        if (n)
            p[3] = a;
        if (n > 1)
            p[4] = b;
    }
    p[11] = check(p) ^ bad;
    if (write(fd, p, sizeof p) != sizeof p)
        _exit(2);
}
void sensor_tick(int fd, int t) {
    static int ranges[3], loss[2];
    // Tick zero also starts a new drive in the existing sensor process.
    if (t == 0) {
        ranges[0] = ranges[1] = 1200;
        ranges[2] = loss[0] = loss[1] = 0;
    }
    for (int i = 0; i < cfg.n; i++) {
        Event *e = &cfg.events[i];
        if (e->t != t)
            continue;
        int *a = e->a;
        switch (e->kind) {
        case REQUEST:
            emit(fd, 0x100, 1, *a, 0, 0, false);
            break;
        case COOL:
        case TEMP:
            emit(fd, e->kind == COOL ? 0x110 : 0x120, 1, *a + 40, 0, 0, false);
            break;
        case RANGE:
            memcpy(ranges, a, sizeof ranges);
            break;
        case CLOSE:
            emit(fd, 0x160, 2, a[0], a[1], 0, false);
            break;
        case CLEAR:
        case OBD:
            emit(fd, 0x170, 1, e->kind == CLEAR, 0, 0, false);
            break;
        case UNKNOWN:
            emit(fd, 0x666, 1, 155, 0, 0, false);
            break;
        case SIZE:
            emit(fd, 0x100, 2, 155, 0, 0, false);
            break;
        case BURST:
            for (int j = 0; j < *a; j++)
                emit(fd, 0x100, 1, a[1], 0, 0, false);
            break;
        case BADSUM:
            emit(fd, 0x100, 1, 155, 0, 0, true);
            break;
        case LOSS:
            loss[*a] = a[1];
            break;
        default:
            break;
        }
    }
    int d[2];
    for (int i = 0; i < 2; i++)
        d[i] = loss[i] ? -30000 - loss[i] : ranges[i];
    emit(fd, 0x130, 6, d[0], d[1], ranges[2], false);
}
static void request(Car *v, uint8_t *p) { v->request = *p; }
static void coolant(Car *v, uint8_t *p) { v->cool = *p - 40; }
static void temp(Car *v, uint8_t *p) { v->temp = *p - 40; }
static int unpack(uint8_t *p) { return (int16_t)((p[0] << 8) | p[1]); }
static void range(Car *v, uint8_t *p) {
    for (int i = 0; i < 2; i++)
        v->s[i].value = unpack(p + 2 * i) / 10.;
    v->closing = unpack(p + 4) / 10.;
}
static void block(Car *v, uint8_t *p) {
    v->blocked[8 * p[0] + p[1]] = true;
    note(v, "CAN 0x160 closure %d/%d", p[0], p[1]);
    plan(v);
}
static void diag(Car *v, uint8_t *p) {
    if (*p)
        v->clear = true;
    else
        v->diagnose = true;
}
void receive_frame(Car *v, uint8_t *p) {
    static const struct {
        uint16_t id;
        uint8_t size;
        void (*apply)(Car *, uint8_t *);
    } ids[] = {{0x100, 1, request}, {0x110, 1, coolant}, {0x120, 1, temp},
               {0x130, 6, range},   {0x160, 2, block},   {0x170, 1, diag}};
    uint16_t id = p[0] * 256 + p[1];
    v->total++;
    const char *why = "unknown";
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++)
        if (ids[i].id == id) {
            int count = ++v->counts[i];
            if (count == 6)
                v->flood++;
            if (count > 5)
                why = "flood";
            else if (p[2] != ids[i].size)
                why = "length";
            else if (check(p) != p[11])
                why = "checksum";
            else if ((id == 0x160 && (p[3] > 7 || p[4] > 7)) || (id == 0x100 && p[3] > 160) ||
                     (id == 0x170 && p[3] > 1) || ((id == 0x110 || id == 0x120) && p[3] > 240))
                why = "bounds";
            else {
                ids[i].apply(v, p + 3);
                v->accepted++;
                return;
            }
            break;
        }
    v->rejected++;
    v->security++;
    note(v, "Rejected 0x%03X %s", id, why);
    trigger(v, "CAN");
}
