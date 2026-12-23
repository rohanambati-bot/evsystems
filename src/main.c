#include "ev.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
volatile sig_atomic_t quitting;
static void interrupt(int sig) { quitting = sig; }
void die(const char *s) {
    perror(s);
    exit(1);
}
static FILE *open_log(const char *name) {
    FILE *f = fopen(name, "w");
    if (!f)
        die(name);
    return f;
}
// Extra presentation data is kept separate from the incident replay schema.
static void web_snapshot(FILE *out, Car *v) {
    if (!v->t)
        fputs("time,total,accepted,closing,regen,until,grid,route,faults\n", out);
    fprintf(out, "%d,%d,%d,%.1f,%.4f,%d,", v->t, v->total, v->accepted, v->closing,
            v->recovered, v->until);
    for (int cell = 0; cell < 64; cell++)
        fputc(tile(v, cell), out);
    fprintf(out, ",%d", v->cell);
    for (int i = 0; i < v->steps; i++)
        fprintf(out, " %d", v->route[i]);
    fputc(',', out);
    for (Fault *fault = v->faults; fault; fault = fault->next)
        fprintf(out, "%s%s", fault->code, fault->next ? " " : "");
    fputc('\n', out);
}

static int run_scenario(Car *v, bool *restart) {
    *restart = false;
    if (rename("logs/output.log", "logs/output.previous.log") && errno != ENOENT)
        die("rotate");
    FILE *web = getenv("SMARTEV_WEB") ? open_log("logs/web.csv") : NULL;
    v->trace = open_log("logs/telemetry.csv");
    v->log = open_log("logs/output.log");
    v->gps = open_log("logs/gps.csv");
    setvbuf(v->log, NULL, _IOLBF, 0);
    setvbuf(v->gps, NULL, _IOLBF, 0);
    setvbuf(v->trace, NULL, _IOLBF, 0);
    fprintf(v->gps, "time,row,column,latitude,longitude\n");
    plan(v);
    int result = 0;
    // Cooperative scheduler: finish every task before advancing logical time.
    for (v->t = 0; !quitting; v->t++) {
        if (v->t)
            v->events[0] = v->trigger[0] = 0;
        int request = v->request;
        unsigned old = v->warnings;
        expire(v);
        if (!exchange(v)) {
            if (!quitting) {
                note(v, "IPC failure");
                trigger(v, "controller");
                record_tick(v);
                result = 1;
            }
            break;
        }
        if (request != v->request)
            note(v, "Driver request %d km/h", v->request);
        if (v->t && v->speed > 0) {
            // Remove arithmetic noise at exact charge thresholds.
            v->charge = fmax(0, v->charge - 100. * 10 * 100 / (50 * 3600));
            if (fabs(v->charge - round(v->charge)) < 1e-10)
                v->charge = round(v->charge);
        }
        diagnostics(v);
        decide(v);
        control(v);
        navigate(v);
        if (v->warnings != old) {
            char warnings[96];
            warning_text(v->warnings, warnings, sizeof warnings);
            note(v, "Warnings %s", warnings);
        }
        if (!record_tick(v))
            result = 1;
        if (web)
            web_snapshot(web, v);
        display(v);
        if (v->t >= 70 && (!cfg.complete || v->cell == 63)) {
            if (cfg.ui)
                *restart = wait_tick(v, true);
            break;
        }
        if (v->t >= 70 && ((!v->steps && !(v->warnings & HAZARD)) || !v->charge || !v->request ||
                           (v->warnings & HOT))) {
            note(v, "Cannot complete route");
            result = 1;
            break;
        }
        *restart = wait_tick(v, false);
        if (*restart || quitting)
            break;
        if (v->t >= 1000) {
            result = 1;
            break;
        }
    }
    note(v, "Final position %d/%d frames=%d accepted=%d rejected=%d floods=%d", v->cell / 8,
         v->cell % 8, v->total, v->accepted, v->rejected, v->flood);
    while (v->faults) {
        Fault *p = v->faults;
        v->faults = p->next;
        free(p);
    }
    if (web && fclose(web))
        die("web trace");
    if ((v->incident && fclose(v->incident)) || fclose(v->trace) || fclose(v->log) ||
        fclose(v->gps))
        die("logs");
    return result;
}
static int drive(Car *v) {
    // Guard the shared CSV files before rotating a previous drive.
    int lock = open("logs/.drive.lock", O_CREAT | O_RDWR, 0600);
    if (lock < 0)
        die("drive lock");
    if (flock(lock, LOCK_EX | LOCK_NB)) {
        fprintf(stderr, "Cannot lock logs. Close any active drive in this directory first.\n");
        close(lock);
        return 1;
    }
    if (cfg.advanced)
        key_init();
    start_workers();
    if (cfg.ui)
        screen(true);
    const Car initial = *v;
    bool restart;
    int result = 0;
    do {
        *v = initial;
        result |= run_scenario(v, &restart);
    } while (restart && !quitting);
    if (cfg.ui) {
        screen(false);
        printf("%ds  %s  position (%d,%d)  charge %.4f%%  CAN %d accepted / %d rejected\n", v->t,
               states[v->state], v->cell / 8, v->cell % 8, v->charge, v->accepted, v->rejected);
        if (result)
            fprintf(stderr, "Run failed. See logs/output.log for details.\n");
    }
    stop_workers();
    close(lock);
    return quitting > 1 ? 128 + quitting : result;
}
int main(int argc, char **argv) {
    Car car = {.cool = 75, .temp = 30, .charge = 80, .recovery = 3, .status = "NONE"};
    const char *file = NULL;
    int initial = -1;
    bool standard = false;
    for (int i = 1; i < argc; i++) {
        char *s = argv[i];
        if (argc == 2 && !strcmp(s, "--list-incidents"))
            return replay(NULL, false);
        if (argc == 3 && (!strcmp(s, "--replay") || !strcmp(s, "--export")))
            return replay(argv[2], !strcmp(s, "--export"));
        if (!strcmp(s, "--help")) {
            puts(
                "./run.sh [--standard|--advanced] [--scenario FILE] [--battery 0..100] [--fast] "
                "[--dashboard] [--paused] [--complete-route]\n--demo  Advanced dashboard paused at "
                "startup. --web opens browser playback via run.sh. n step, e next event, r restart, ? help.\n--test | --list-incidents | --replay "
                "ID|latest | "
                "--export ID|latest");
            return 0;
        }
        if (!strcmp(s, "--demo")) {
            cfg.advanced = true;
            cfg.paused = true;
        }
        if (!strcmp(s, "--dashboard") || !strcmp(s, "--paused") || !strcmp(s, "--demo")) {
            if (!strcmp(s, "--paused"))
                cfg.paused = true;
            cfg.ui = isatty(0) && isatty(1) && getenv("TERM") && strcmp(getenv("TERM"), "dumb");
            continue;
        }
        if (!strcmp(s, "--fast"))
            cfg.delay = 0;
        else if (!strcmp(s, "--complete-route"))
            cfg.complete = true;
        else if (!strcmp(s, "--standard"))
            standard = true;
        else if (!strcmp(s, "--advanced"))
            cfg.advanced = true;
        else if (!strcmp(s, "--scenario") && i + 1 < argc)
            file = argv[++i];
        else if (!strcmp(s, "--battery") && i + 1 < argc && number(argv[++i], &initial, 0, 100))
            continue;
        else {
            fprintf(stderr, "Invalid option or argument: %s\n", s);
            return 2;
        }
    }
    if (standard && cfg.advanced) {
        fprintf(stderr, "Choose either --standard or --advanced/--demo.\n");
        return 2;
    }
    if (cfg.paused && !cfg.ui)
        fprintf(stderr, "Interactive terminal unavailable. Continuing in text mode.\n");
    if (file && !standard)
        cfg.advanced = true;
    if (!load(file ? file : cfg.advanced ? "scenarios/advanced.csv" : "scenarios/standard.csv")) {
        fprintf(stderr, "Cannot load scenario\n");
        return 2;
    }
    for (int i = 0; i < cfg.n; i++) {
        Event *e = &cfg.events[i];
        if (e->kind == RECOVERY)
            car.recovery = e->a[0];
        if (e->kind == CHARGE)
            car.charge = e->a[0];
    }
    if (initial >= 0)
        car.charge = initial;
    car.advanced = cfg.advanced;
    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, interrupt);
    signal(SIGTERM, interrupt);
    return drive(&car);
}
