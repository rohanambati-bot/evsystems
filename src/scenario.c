#include "ev.h"
#include <errno.h>
Config cfg = {.delay = 1000};
bool number(const char *s, int *out, int lo, int hi) {
    char *end;
    errno = 0;
    long n = strtol(s, &end, 10);
    if (errno || end == s || *end || n < lo || n > hi)
        return false;
    *out = n;
    return true;
}
static bool parse(Event *e, char *line) {
    static const struct {
        char *name;
        int n, lo[10], hi[10];
    } rules[] = {{"speed", 1, {0}, {160}},
                 {"coolant", 1, {-40}, {200}},
                 {"temp", 1, {-40}, {200}},
                 {"range", 3, {-100, -100, -1000}, {5000, 5000, 1000}},
                 {"block", 2, {0}, {7, 7}},
                 {"clear", 0, {0}, {0}},
                 {"obd", 0, {0}, {0}},
                 {"unknown", 0, {0}, {0}},
                 {"size", 0, {0}, {0}},
                 {"burst", 2, {1, 0}, {32, 160}},
                 {"checksum", 0, {0}, {0}},
                 {"udp", 1, {0}, {1}},
                 {"charge", 1, {0}, {100}},
                 {"loss", 2, {0, 0}, {1, 2}},
                 {"recovery", 1, {1}, {30}},
                 {"hazard",
                  10,
                  {1, 1, 1, 0, 0, 1, -999, 0, 1, 0},
                  {65535, 255, 3, 7, 7, 3, 9999, 9999, 65535, 1}},
                 {"expect", 2, {0}, {0}}};
    if (!*line || line[0] == ',' || strstr(line, ",,") || line[strlen(line) - 1] == ',')
        return false;
    char *t = strtok(line, ","), *key = strtok(NULL, ",");
    if (!key || !number(t, &e->t, 0, 70))
        return false;
    for (int k = 0; k <= EXPECT; k++)
        if (!strcmp(key, rules[k].name)) {
            e->kind = k;
            for (int i = 0; i < rules[k].n; i++) {
                char *p = strtok(NULL, ",");
                if (!p)
                    return false;
                if (k == EXPECT) {
                    if (strlen(p) >= (i ? 64 : 32) ||
                        strspn(
                            p,
                            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") !=
                            strlen(p))
                        return false;
                    strcpy(i ? e->wanted : e->field, p);
                } else if (!number(p, &e->a[i], rules[k].lo[i], rules[k].hi[i]))
                    return false;
            }
            return !strtok(NULL, ",") && ((k != CHARGE && k != RECOVERY) || !e->t) &&
                   (cfg.advanced || k < LOSS || k == EXPECT);
        }
    return false;
}
bool load(const char *file) {
    FILE *f = fopen(file, "r");
    if (!f)
        return false;
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    int row = 0;
    bool ok = true;
    while ((len = getline(&line, &cap, f)) >= 0) {
        row++;
        if (len > 255 || memchr(line, 0, len)) {
            ok = false;
            break;
        }
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = 0;
        if (strchr(line, '\r')) {
            ok = false;
            break;
        }
        if (row == 1)
            ok = !strcmp(line, "time,event,args");
        else
            ok = cfg.n < MAX_EVENTS && parse(&cfg.events[cfg.n++], line);
        if (!ok)
            break;
    }
    ok = ok && !ferror(f) && cfg.n > 0;
    free(line);
    fclose(f);
    if (!ok)
        fprintf(stderr, "Invalid CSV near line %d\n", row);
    return ok;
}
