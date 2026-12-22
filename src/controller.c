#include "ev.h"
const char *states[] = {"CRUISE", "SLOW", "BRAKE", "STOPPED"};
const char *health[] = {"HEALTHY", "DEGRADED", "STALE", "FAILED"};
bool fault(Car *v, const char *code, bool active) {
    Fault **p = &v->faults;
    while (*p && strcmp((*p)->code, code))
        p = &(*p)->next;
    if (active && !*p) {
        *p = calloc(1, sizeof(Fault));
        if (!*p)
            die("DTC");
        strcpy((*p)->code, code);
        note(v, "Set %s", code);
    } else if (!active && *p) {
        Fault *old = *p;
        *p = old->next;
        free(old);
        note(v, "Cleared %s", code);
    }
    return *p && active;
}
void diagnostics(Car *v) {
    bool was_on = v->fan;
    if (v->cool >= 90)
        v->fan = true;
    if (v->cool <= 80)
        v->fan = false;
    if (was_on != v->fan)
        note(v, "Fan %s at %d C", v->fan ? "on" : "off", v->cool);
    if (v->temp > 60)
        fault(v, "P0A7E", true);
    if (v->diagnose) {
        note(v, "OBD 0x0D=%.1f 0x05=%d 0x5B=%.3f", v->speed, v->cool, v->charge);
        for (Fault *p = v->faults; p; p = p->next)
            note(v, "DTC %s", p->code);
        v->diagnose = false;
    }
    if (v->clear) {
        if (v->temp > 60)
            note(v, "Clear denied: hot battery");
        else
            fault(v, "P0A7E", false);
        v->clear = false;
    }
}
static bool latched(Car *v) {
    for (Fault *p = v->faults; p; p = p->next)
        if (!strcmp(p->code, "P0A7E"))
            return true;
    return false;
}
void decide(Car *v) {
    unsigned old = v->warnings;
    bool hot = latched(v), remote = v->t < v->until, low = v->charge < 20;
    v->warnings = (hot ? HOT : 0) | (low ? LOW : 0) | (remote ? REMOTE : 0) |
                  (v->danger ? OBSTACLE : 0) | (v->uncertain ? UNCERTAIN : 0) |
                  (!v->charge ? EMPTY : 0);
    for (int i = 0; i < 64; i++)
        if (v->hazards[i].id)
            v->warnings |= HAZARD;
    if (hot && !(old & HOT))
        trigger(v, "thermal");
    if (v->danger && !(old & OBSTACLE))
        trigger(v, "emergency");
    State before = v->state;
    State state = CRUISE;
    int target = v->request;
    char *why = "driver";
    if (hot) {
        state = STOPPED;
        target = 0;
        why = "battery overtemperature";
    } else if (v->danger) {
        state = BRAKE;
        target = 0;
        why = "collision risk";
    } else if (remote) {
        state = SLOW;
        target = target < 20 ? target : 20;
        why = "V2V BRAKE";
    } else if (low) {
        state = SLOW;
        target = fmin(30, target);
        why = "low battery";
    }
    if (!hot && !v->danger) {
        if (!v->charge) {
            state = STOPPED;
            target = 0;
            why = "depleted";
        } else if (v->advanced && !v->s[0].available && !v->s[1].available) {
            state = STOPPED;
            target = 0;
            why = "no ranging";
        } else if (!v->request) {
            state = STOPPED;
            why = "driver stop";
        } else if (v->advanced && v->uncertain && target > 30) {
            target = 30;
            state = SLOW;
            why = "sensor caution";
        }
    }
    v->state = state;
    v->target = target;
    v->music = state != BRAKE && state != STOPPED;
    if (!v->t || before != state || strcmp(v->reason, why))
        note(v, "%s -> %s (%s)", v->t ? states[before] : "START", states[state], why);
    strcpy(v->reason, why);
}
void control(Car *v) {
    double error = v->target - v->speed;
    double integral = fmax(-40, fmin(40, v->integral + error));
    double output = v->target / 1.6 + 2 * error + .15 * integral + .3 * (error - v->previous);
    if (output >= 0 && output <= 100)
        v->integral = integral;
    v->previous = error;
    v->pwm = fmin(100, fmax(0, output));
    if (!v->target) {
        v->pwm = 0;
        v->previous = v->integral = 0;
    }
    double before = v->speed;
    if (v->t) {
        if (v->state == BRAKE)
            v->speed = fmax(0, before - 22);
        else if (!v->target)
            v->speed = v->advanced && v->uncertain && !v->s[0].available && !v->s[1].available &&
                               !(v->warnings & (HOT | EMPTY))
                           ? fmax(0, before - 12)
                           : 0;
        else
            v->speed = fmax(0, before + fmax(-12, fmin(9, (1.6 * v->pwm - before) * .18)));
    }
    v->recovered = v->state == BRAKE ? fmin(100 - v->charge, .02 * (before - v->speed)) : 0;
    v->charge += v->recovered;
    v->warnings &= ~FAST;
    if (v->speed > 80)
        v->warnings |= FAST;
}
