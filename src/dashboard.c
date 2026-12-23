#include "ev.h"
#include <ncurses.h>
#include <time.h>

enum { NORMAL = 1, CAUTION, CRITICAL, INFO };
static bool paused, details, seeking, guide;
static void restore(void) {
    if (!isendwin())
        endwin();
}
void screen(bool enable) {
    if (!enable) {
        restore();
        return;
    }
    paused = cfg.paused;
    initscr();
    atexit(restore);
    noecho();
    cbreak();
    curs_set(0);
    keypad(stdscr, true);
    if (has_colors()) {
        start_color();
        short colors[] = {COLOR_GREEN, COLOR_YELLOW, COLOR_RED, COLOR_CYAN};
        for (int i = 0; i < 4; i++)
            init_pair(i + 1, colors[i], COLOR_BLACK);
    }
}
static void title(int y, int x, const char *label) {
    attrset(A_BOLD | COLOR_PAIR(INFO));
    mvaddstr(y, x, label);
    attrset(A_NORMAL);
}
static void help_view(void) {
    title(2, 2, "PLAYBACK");
    mvaddstr(4, 2, "n    Step one simulated second. Every tick runs all controller tasks.");
    mvaddstr(5, 2, "e    Advance through quiet ticks and pause at the next logged event.");
    mvaddstr(6, 2, "d    Switch between network counters and diagnostic readings.");
    mvaddstr(7, 2, "+/-  Change playback rate. Space toggles pause. q exits safely.");
    mvaddstr(8, 2, "r    Restart this scenario at 0 seconds, paused. Incidents are kept.");
    title(9, 2, "READING THE MAP");
    mvaddstr(11, 2, "@ car    G goal    * planned route    # wall or closure    . open");
    mvaddstr(12, 2, "P pothole    W water    O obstruction    Coordinates are row, column.");
    mvaddstr(13, 2, "A* chooses the lowest cost route. Severe water or obstructions block it.");
    title(15, 2, "READING A DECISION");
    mvaddstr(17, 2, "Demand is the driver request. Target includes active limits.");
    mvaddstr(18, 2, "PWM is motor duty. SOC is battery charge. DTC is a diagnostic code.");
    mvaddstr(19, 2, "TTC below 2 seconds requests emergency braking. -- means unavailable.");
    mvaddstr(20, 2, "Last V2V is historical. Active warnings describe the current tick.");
    title(22, 2, "?  Return to dashboard");
}
static void map_view(Car *v, int x) {
    title(2, x, "ROUTE");
    for (int i = 0; i < 64; i++) {
        char c = tile(v, i);
        int style = c == '@'               ? A_REVERSE | COLOR_PAIR(NORMAL)
                    : c == '*' || c == 'G' ? A_BOLD | COLOR_PAIR(INFO)
                    : strchr("PWO", c)     ? A_BOLD | COLOR_PAIR(CAUTION)
                    : c == '.'             ? A_DIM
                                           : A_NORMAL;
        attrset(style);
        mvaddch(3 + i / 8, x + 2 * (i % 8), c);
    }
    attrset(A_NORMAL);
    mvprintw(11, x, "@ (%d,%d)  G (7,7)", v->cell / 8, v->cell % 8);
    if (v->steps)
        mvprintw(12, x, "%d steps left", v->steps);
    else
        title(12, x, v->cell == 63 ? "Arrived" : "No route");
}
static void instruments(Car *v, int x) {
    title(2, 2, "VEHICLE");
    attrset(A_BOLD | COLOR_PAIR(v->state >= BRAKE ? CRITICAL : v->warnings ? CAUTION : NORMAL));
    mvprintw(3, 2, "%6.2f km/h   %s", v->speed, states[v->state]);
    attrset(A_NORMAL);
    mvprintw(4, 2, "Demand %3d   Target %3d", v->request, v->target);
    mvprintw(5, 2, "PWM  %6.2f%%", v->pwm);
    mvprintw(6, 2, "SOC  %6.2f%%", v->charge);
    for (int i = 0; i < 10; i++) {
        mvaddch(5, 15 + i, i < lround(v->pwm / 10) ? ACS_BLOCK : ACS_HLINE);
        mvaddch(6, 15 + i, i < lround(v->charge / 10) ? ACS_BLOCK : ACS_HLINE);
    }
    mvprintw(7, 2, "Music %-3s    Fan %s", v->music ? "on" : "off", v->fan ? "on" : "off");
    title(2, x, "HEALTH");
    mvprintw(3, x, "Pack %d C  Coolant %d C", v->temp, v->cool);
    for (int i = 0; i < 2; i++) {
        Sensor *s = &v->s[i];
        attrset(COLOR_PAIR(s->health == FAILED    ? CRITICAL
                           : s->health == HEALTHY ? NORMAL
                                                  : CAUTION));
        mvprintw(4 + i, x, "%-6s %-8s ", i ? "Camera" : "LiDAR", health[s->health]);
        if (s->value > 0 && (!v->advanced || s->available))
            printw("%5.1f m", s->value);
        else
            addstr("     --");
    }
    attrset(A_NORMAL);
    mvaddstr(6, x, "TTC   ");
    if (v->ttc >= 0)
        printw("%.2f s", v->ttc);
    else
        addstr("--");
    mvprintw(7, x, "DTC %s", v->faults ? "" : "none");
    for (Fault *p = v->faults; p; p = p->next)
        printw("%s ", p->code);
}
static void readings(Car *v) {
    title(9, 2, details ? "DIAGNOSTICS" : "SECURITY");
    if (details) {
        mvprintw(10, 2, "0x0D %.2f km/h   0x05 %d C   0x5B %.3f%%", v->speed, v->cool, v->charge);
        mvaddstr(11, 2, "Range ");
        if (v->fused > 0)
            printw("%.2f m", v->fused);
        else
            addstr("--");
        printw("    Closing %.1f m/s", v->closing);
        mvprintw(12, 2, "Regen this tick  +%.4f percentage points", v->recovered);
    } else {
        mvprintw(10, 2, "CAN %d   Accepted %d   Rejected %d   Floods %d", v->total, v->accepted,
                 v->rejected, v->flood);
        mvprintw(11, 2, "Last V2V  %s", v->status);
        if (strcmp(v->status, "NONE"))
            printw(" at %ds", v->last_udp);
        if (v->until > v->t)
            mvprintw(12, 2, "Remote speed limit  %ds remaining", v->until - v->t);
        else
            mvprintw(12, 2, "Security events %d   Recorder %s", v->security,
                     v->incident ? v->incident_id : "ready");
    }
}
static void draw(Car *v, bool final) {
    erase();
    if (COLS < 78 || LINES < 24) {
        mvaddnstr(0, 0, "Paused | Resize to 78 x 24 or q to exit", COLS - 1);
        refresh();
        return;
    }
    int w = COLS < 112 ? COLS : 112;
    attrset(A_BOLD | COLOR_PAIR(INFO));
    mvprintw(0, 2, "SmartEV Nexus   /   %s    %03d s    %s", v->advanced ? "ADVANCED" : "STANDARD",
             v->t,
             final             ? "FINISHED"
             : paused || guide ? "PAUSED"
                               : "LIVE");
    if (cfg.delay)
        mvprintw(0, w - 13, "%5.1fx", 1000. / cfg.delay);
    else
        mvaddstr(0, w - 12, "FAST");
    attrset(A_DIM);
    mvhline(1, 2, ACS_HLINE, w - 4);
    attrset(A_NORMAL);
    if (guide) {
        help_view();
        refresh();
        return;
    }
    instruments(v, (w - 20) / 2);
    map_view(v, w - 21);
    readings(v);
    int y = LINES - 2;
    if (y > 27)
        y = 27;
    attrset(A_BOLD | COLOR_PAIR(v->state >= BRAKE ? CRITICAL : v->warnings ? CAUTION : NORMAL));
    mvprintw(14, 2, "Decision   %s", v->reason);
    char names[96];
    warning_text(v->warnings, names, sizeof names);
    mvprintw(15, 2, "Warnings   %s", names);
    title(17, 2, "EVENT TIMELINE");
    int n = v->lines < y - 18 ? v->lines : y - 18;
    if (n > 8)
        n = 8;
    for (int i = 0; i < n; i++) {
        const char *line = v->timeline[(v->lines - n + i) % 8];
        attrset(atoi(line) == v->t ? A_BOLD : A_NORMAL);
        mvaddnstr(18 + i, 2, line, w - 4);
    }
    attrset(A_REVERSE);
    mvaddstr(y, 2,
             final ? " n finish   r restart   d diagnostics   ? help   q exit "
                   : " Space play  n step  e event  r restart  +/- rate  d data  ? help  q exit ");
    attrset(A_NORMAL);
    refresh();
}
bool wait_tick(Car *v, bool final) {
    if (!cfg.ui) {
        struct timespec delay = {cfg.delay / 1000, cfg.delay % 1000 * 1000000L};
        nanosleep(&delay, NULL);
        return false;
    }
    // Event stepping skips presentation only. Every intervening tick is simulated.
    if (seeking && !final && !*v->events)
        return false;
    seeking = false;
    if (final && cfg.paused)
        paused = true;
    do {
        draw(v, final);
        bool small = COLS < 78 || LINES < 24;
        timeout(paused || guide || small ? 200 : cfg.delay);
        int key = getch();
        if (key == 'q') {
            quitting = 1;
            return false;
        }
        if (small)
            continue;
        if (key == 'r' || key == 'R') {
            paused = true;
            guide = details = false;
            return true;
        }
        if (key == '?') {
            guide = !guide;
            continue;
        }
        if (guide)
            continue;
        if (key == ' ') {
            if (final)
                return false;
            paused = !paused;
            continue;
        }
        if (key == 'n' || key == 'e') {
            paused = true;
            seeking = key == 'e';
            return false;
        }
        if (key == 'd')
            details = !details;
        if (key == '+')
            cfg.delay = cfg.delay <= 50 ? 0 : cfg.delay / 2;
        if (key == '-')
            cfg.delay = cfg.delay ? fmin(2000, 2 * cfg.delay) : 50;
        if (key == ERR && !paused)
            return false;
    } while (!quitting);
    return false;
}
