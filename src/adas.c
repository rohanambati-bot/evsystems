#include "ev.h"
double fuse(double a, double b, double x, double y) {
    if (!(a > 0 && b > 0 && x > 0 && y > 0) || !isfinite(a + b + x + y))
        return -1;
    return (a * y + b * x) / (x + y);
}
static void monitor(Car *v, int i) {
    Sensor *s = &v->s[i];
    Health old = s->health;
    double d = s->value;
    bool missing = d == -3000.1, stale = d == -3000.2;
    if (missing || stale || d <= 0 || d > 250) {
        s->age++;
        s->good = 0;
        s->available = false;
        s->health = (!missing && !stale) || s->age >= 4 ? FAILED
                    : stale || s->age >= 2              ? STALE
                                                        : DEGRADED;
    } else {
        bool jump = s->last > 0 && fabs(d - s->last) > 110;
        s->last = d;
        s->age = 0;
        if (jump) {
            s->health = DEGRADED;
            s->good = 0;
        } else if (++s->good >= v->recovery)
            s->health = HEALTHY;
        s->available = true;
    }
    if (old != s->health) {
        note(v, "%s %s", i ? "Camera" : "LiDAR", health[s->health]);
        if (old == HEALTHY || s->health == FAILED)
            trigger(v, "sensor");
        fault(v, i ? "C1002" : "C1001", s->health != HEALTHY);
    }
}
void assess(Car *v) {
    Sensor *a = v->s, *b = a + 1;
    double l = a->value, c = b->value;
    v->fused = fuse(l, c, .04, .16);
    if (v->advanced) {
        monitor(v, 0);
        monitor(v, 1);
        bool mismatch = a->available && b->available && fabs(l - c) > 5;
        v->uncertain = mismatch || a->health != HEALTHY || b->health != HEALTHY;
        if (mismatch)
            note(v, "Range disagreement");
        if (v->uncertain)
            v->fused = a->available ? (b->available ? fmin(l, c) : l) : b->available ? c : -1;
    }
    v->ttc = v->closing > 0 && v->fused > 0 ? v->fused / v->closing : -1;
    v->danger = v->ttc >= 0 && v->ttc < 2;
}
