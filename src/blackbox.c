#include "ev.h"
#include <dirent.h>
static const char header[] =
    "time,speed,request,target,pwm,charge,temp,coolant,lidar,camera,fused,ttc,row,column,state,"
    "warnings,security,reason,fan,music,lhealth,chealth,udp,steps,rejected,flood,trigger,events\n";
static bool compare(Car *v, char *row) {
    bool ok = true;
    for (int i = 0; i < cfg.n; i++) {
        Event *e = &cfg.events[i];
        if (e->kind != EXPECT || e->t != v->t)
            continue;
        char keys[ROW], values[ROW], *kctx, *vctx;
        strcpy(keys, header);
        strcpy(values, row);
        char *k = strtok_r(keys, ",\n", &kctx), *value = strtok_r(values, ",\n", &vctx);
        while (k && strcmp(e->field, k)) {
            k = strtok_r(NULL, ",\n", &kctx);
            value = strtok_r(NULL, ",\n", &vctx);
        }
        bool pass = k && value && !strcmp(e->wanted, value);
        fprintf(cfg.ui ? v->log : stdout, "CHECK,%d,%s,%s,%s,%s\n", v->t, e->field, e->wanted,
                value ? value : "missing", pass ? "PASS" : "FAIL");
        if (!pass)
            ok = false;
    }
    return ok;
}
bool record_tick(Car *v) {
    char line[ROW];
    int n =
        snprintf(line, sizeof line,
                 "%d,%.3f,%d,%d,%.3f,%.4f,%d,%d,%.1f,%.1f,%.2f,%.2f,%d,%d,%s,%u,%d,%s,%d,%d,%s,%s,%"
                 "s,%d,%d,%d,%s,%s\n",
                 v->t, v->speed, v->request, v->target, v->pwm, v->charge, v->temp, v->cool,
                 v->s[0].value, v->s[1].value, v->fused, v->ttc, v->cell / 8, v->cell % 8,
                 states[v->state], v->warnings, v->security, v->reason, v->fan, v->music,
                 health[v->s[0].health], health[v->s[1].health], v->status, v->steps, v->rejected,
                 v->flood, *v->trigger ? v->trigger : "-", *v->events ? v->events : "-");
    if (n < 0 || n >= ROW)
        die("trace size");
    if (!v->t)
        fputs(header, v->trace);
    fputs(line, v->trace);
    if (*v->trigger) {
        if (!v->incident) {
            char path[] = "incidents/event-XXXXXX";
            int fd = mkstemp(path);
            if (fd < 0 || !(v->incident = fdopen(fd, "w")))
                die("incident");
            setvbuf(v->incident, NULL, _IOLBF, 0);
            fputs(header, v->incident);
            strcpy(v->incident_id, path + strlen("incidents/"));
            note(v, "Incident capture started");
            for (int i = v->t > HISTORY ? v->t - HISTORY : 0; i < v->t; i++)
                fputs(v->history[i % HISTORY], v->incident);
        }
        v->post = 5;
    }
    if (v->incident) {
        fputs(line, v->incident);
        if (v->post == 5) {
            // Keep the most recently triggered recording addressable after fast runs.
            FILE *latest = fopen("incidents/.latest.tmp", "w");
            if (!latest)
                die("incident index");
            fprintf(latest, "%s\n", v->incident_id);
            if (fclose(latest) || rename("incidents/.latest.tmp", "incidents/.latest"))
                die("incident index");
        }
        if (!v->post--) {
            if (fclose(v->incident))
                die("incident");
            v->incident = NULL;
        }
    }
    strcpy(v->history[v->t % HISTORY], line);
    return compare(v, line);
}
int replay(const char *id, bool summary) {
    if (!id) {
        DIR *d = opendir("incidents");
        if (!d)
            return 1;
        struct dirent *e;
        while ((e = readdir(d)))
            if (!strncmp(e->d_name, "event-", 6))
                puts(e->d_name);
        closedir(d);
        return 0;
    }
    char latest[32];
    if (!strcmp(id, "latest")) {
        FILE *index = fopen("incidents/.latest", "r");
        if (!index || !fgets(latest, sizeof latest, index)) {
            if (index)
                fclose(index);
            fprintf(stderr,
                    "No indexed incident. Use --list-incidents to select an older recording.\n");
            return 1;
        }
        fclose(index);
        latest[strcspn(latest, "\n")] = 0;
        id = latest;
    }
    if (strlen(id) != 12 || strncmp(id, "event-", 6) ||
        strspn(id + 6, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") != 6)
        return 2;
    char path[80];
    snprintf(path, sizeof path, "incidents/%s", id);
    FILE *f = fopen(path, "r");
    if (!f)
        die(path);
    char line[ROW];
    if (!fgets(line, sizeof line, f) || strcmp(line, header)) {
        fprintf(stderr, "Invalid recording header\n");
        fclose(f);
        return 1;
    }
    FILE *out = stdout;
    if (summary) {
        snprintf(path, sizeof path, "reports/%s.csv", id);
        out = fopen(path, "w");
        if (!out)
            die(path);
        fprintf(out, "time,trigger,state,reason,events\n");
    } else
        printf("SmartEV Nexus   /   %s   /   Recorded telemetry\n", id);
    int rc = 0;
    while (fgets(line, sizeof line, f)) {
        char *a[28];
        int i = 0;
        for (char *p = strtok(line, ",\n"); p && i < 28; p = strtok(NULL, ",\n"))
            a[i++] = p;
        if (i != 28) {
            rc = 1;
            break;
        }
        if (summary) {
            if (strcmp(a[26], "-"))
                fprintf(out, "%s,%s,%s,%s,%s\n", a[0], a[26], a[14], a[17], a[27]);
        } else {
            char names[96];
            int warnings;
            if (!number(a[15], &warnings, 0, 255)) {
                rc = 1;
                break;
            }
            warning_text(warnings, names, sizeof names);
            printf("%4ss %s speed=%s target=%s PWM=%s%% because %s\n", a[0], a[14], a[1], a[3],
                   a[4], a[17]);
            if (strcmp(a[26], "-"))
                printf("      Trigger %s  |  SOC %s%%  |  Pack %s C  |  Warnings %s\n", a[26], a[5],
                       a[6], names);
            if (strcmp(a[27], "-"))
                for (char *event = strtok(a[27], "|"); event; event = strtok(NULL, "|"))
                    printf("      %s\n", event);
        }
    }
    if (ferror(f))
        rc = 1;
    fclose(f);
    if (summary && fclose(out))
        rc = 1;
    if (summary && !rc)
        puts(path);
    return rc;
}
