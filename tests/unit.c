#include "ev.h"
#define CHECK(name, expr) printf("unit-%s,1,%d,%s\n", name, !!(expr), (expr) ? "PASS" : "FAIL")
int main(void) {
    Car v = {.charge = 20, .request = 90};
    decide(&v);
    CHECK("20 percent", v.target == 90);
    v.charge = 19.999;
    decide(&v);
    CHECK("below 20", v.target == 30);
    v.speed = 80;
    control(&v);
    CHECK("80", !(v.warnings & FAST));
    v.speed = 80.01;
    control(&v);
    CHECK("over 80", v.warnings & FAST);
    v = (Car){.t = 1, .speed = 20, .state = BRAKE, .charge = 99.9};
    control(&v);
    CHECK("regen cap", v.charge == 100);
    v.charge = 40;
    control(&v);
    CHECK("no repeat", v.charge == 40);
    v.speed = 10;
    control(&v);
    CHECK("regen", fabs(v.charge - 40.2) < 1e-9);
    CHECK("zero variance", fuse(1, 2, 0, 1) < 0);
    CHECK("negative distance", fuse(-1, 2, 1, 1) < 0);
    CHECK("fusion", fabs(fuse(18, 19, .04, .16) - 18.2) < 1e-9);
    fault(&v, "P0A7E", true);
    fault(&v, "P0A7E", true);
    CHECK("unique", v.faults && !v.faults->next);
    fault(&v, "P0A7E", false);
    v = (Car){.target = 160, .t = 1};
    for (int i = 0; i < 100; i++)
        control(&v);
    CHECK("integral", fabs(v.integral) <= 40);
    CHECK("tracking", fabs(v.speed - 160) < 1);
    return 0;
}
void die(const char *s) {
    perror(s);
    exit(2);
}
