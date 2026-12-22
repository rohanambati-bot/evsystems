#include "ev.h"
#include <stdarg.h>
void note(Car *v, const char *fmt, ...) {
    char msg[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof msg, fmt, args);
    va_end(args);
    char *line = v->timeline[v->lines++ % 8];
    snprintf(line, 180, "%03d %s", v->t, msg);
    if (v->log)
        fprintf(v->log, "%s\n", line);
    if (!cfg.ui && v->log)
        puts(line);
    size_t used = strlen(v->events);
    snprintf(v->events + used, sizeof v->events - used, "%s|", msg);
}
void trigger(Car *v, const char *reason) {
    if (!strstr(v->trigger, reason)) {
        size_t n = strlen(v->trigger);
        snprintf(v->trigger + n, sizeof v->trigger - n, "%s%s", n ? "+" : "", reason);
    }
}
void warning_text(unsigned flags, char *text, size_t cap) {
    static const char *names[] = {"speed", "low SOC", "obstacle", "hot",
                                  "V2V",   "sensors", "hazard",   "empty"};
    snprintf(text, cap, "%s", flags ? "" : "none");
    for (int i = 0; i < 8; i++)
        if (flags & (1u << i)) {
            size_t n = strlen(text);
            snprintf(text + n, cap - n, "%s%s", n ? " / " : "", names[i]);
        }
}
void display(Car *v) {
    if (v->t % 5)
        return;
    char buf[400];
    snprintf(buf, sizeof buf,
             "%3ds speed=%.2f request=%d target=%d PWM=%.2f%% charge=%.4f%% %s music=%s fan=%s "
             "warnings=%u fused=%.2f TTC=%.2f pos=%d/%d",
             v->t, v->speed, v->request, v->target, v->pwm, v->charge, states[v->state],
             v->music ? "on" : "off", v->fan ? "on" : "off", v->warnings, v->fused, v->ttc,
             v->cell / 8, v->cell % 8);
    fprintf(v->log, "%s\n", buf);
    if (!cfg.ui)
        puts(buf);
    int r = v->cell / 8, c = v->cell % 8;
    fprintf(v->gps, "%d,%d,%d,%.4f,%.4f\n", v->t, r, c, 12.934 + .0005 * r, 77.534 + .0005 * c);
}
