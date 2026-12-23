#pragma once
#include <math.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define MAX_EVENTS 512
#define HISTORY 16
#define ROW 1024
typedef enum { CRUISE, SLOW, BRAKE, STOPPED } State;
typedef enum { HEALTHY, DEGRADED, STALE, FAILED } Health;
enum {
    FAST = 1,
    LOW = 2,
    OBSTACLE = 4,
    HOT = 8,
    REMOTE = 16,
    UNCERTAIN = 32,
    HAZARD = 64,
    EMPTY = 128
};
typedef enum {
    REQUEST,
    COOL,
    TEMP,
    RANGE,
    CLOSE,
    CLEAR,
    OBD,
    UNKNOWN,
    SIZE,
    BURST,
    BADSUM,
    WIRE,
    CHARGE,
    LOSS,
    RECOVERY,
    REPORT,
    EXPECT
} Kind;
typedef struct {
    int t;
    Kind kind;
    int a[10];
    char field[32], wanted[64];
} Event;
typedef struct {
    Event events[MAX_EVENTS];
    int n;
    bool advanced, complete, ui, paused;
    int delay;
} Config;
typedef struct Fault {
    char code[8];
    struct Fault *next;
} Fault;
typedef struct {
    int id, sender, type, cell, severity, stamp, end, seq;
} Report;
typedef struct {
    double value, last;
    int age, good;
    Health health;
    bool available;
} Sensor;
typedef struct {
    int t, request, target, cool, temp, until, cell, moving, route[64], steps, cost[64], counts[16],
        total, accepted, rejected, flood, security, recovery, seq, seen[MAX_EVENTS], nseen;
    bool fan, music, blocked[64], advanced, clear, diagnose, danger, uncertain;
    unsigned warnings;
    State state;
    double speed, pwm, charge, integral, previous, closing, fused, ttc;
    Sensor s[2];
    Fault *faults;
    Report hazards[64];
    char reason[40], status[24], trigger[80], timeline[8][180], history[HISTORY][ROW], events[512];
    char incident_id[13];
    int lines, post, last_udp;
    double recovered;
    FILE *log, *gps, *trace, *incident;
} Car;
extern Config cfg;
extern volatile sig_atomic_t quitting;
extern const char *states[], *health[];
void die(const char *);
void note(Car *, const char *, ...);
void trigger(Car *, const char *);
bool load(const char *);
bool number(const char *, int *, int, int);
void plan(Car *);
bool on_route(Car *, int);
char tile(Car *, int);
void navigate(Car *);
void decide(Car *);
void control(Car *);
void assess(Car *);
bool fault(Car *, const char *, bool);
void diagnostics(Car *);
void start_workers(void);
void stop_workers(void);
bool exchange(Car *);
void sensor_tick(int, int);
void receive_frame(Car *, uint8_t *);
void send_reports(int, int);
void verify(Car *, unsigned char *, int);
void expire(Car *);
bool record_tick(Car *);
int replay(const char *, bool);
void display(Car *);
// True requests a fresh drive with the original inputs.
bool wait_tick(Car *, bool);
void warning_text(unsigned, char *, size_t);
void screen(bool);
double fuse(double, double, double, double);
void key_init(void);
