#include "ev.h"
#include <limits.h>
static const char grid[] = "........"
                           ".####..."
                           "....#..."
                           "..#.#.#."
                           "..#...#."
                           "..####.."
                           "......#."
                           "...#....";
bool on_route(Car *v, int x) {
    for (int i = 0; i < v->steps; i++)
        if (v->route[i] == x)
            return true;
    return false;
}
char tile(Car *v, int i) {
    if (i == v->cell)
        return '@';
    if (v->hazards[i].id)
        return " PWO"[v->hazards[i].type];
    if (grid[i] == '#' || v->blocked[i])
        return '#';
    if (i == 63)
        return 'G';
    return on_route(v, i) ? '*' : '.';
}
void plan(Car *v) {
    int g[64], prev[64];
    bool closed[64] = {0};
    for (int i = 0; i < 64; i++)
        g[i] = INT_MAX;
    g[v->cell] = 0;
    v->steps = 0;
    for (;;) {
        int best = INT_MAX, u = -1;
        for (int i = 0; i < 64; i++)
            if (!closed[i] && g[i] != INT_MAX) {
                int f = g[i] + 14 - i / 8 - i % 8;
                if (f < best) {
                    best = f;
                    u = i;
                }
            }
        if (u < 0) {
            note(v, "No route from %d/%d", v->cell / 8, v->cell % 8);
            return;
        }
        if (u == 63)
            break;
        closed[u] = true;
        int next[] = {u + 1, u + 8, u - 1, u - 8};
        for (int j = 0; j < 4; j++) {
            int x = next[j];
            if (x < 0 || x >= 64 || abs(x % 8 - u % 8) > 1 || v->blocked[x] || grid[x] == '#' ||
                v->cost[x] < 0)
                continue;
            int score = g[u] + 1 + v->cost[x];
            if (score < g[x]) {
                g[x] = score;
                prev[x] = u;
            }
        }
    }
    int reverse[64], n = 0;
    for (int x = 63; x != v->cell; x = prev[x])
        reverse[n++] = x;
    while (n)
        v->route[v->steps++] = reverse[--n];
    note(v, "A* %d steps cost %d", v->steps, g[63]);
}
void navigate(Car *v) {
    if (v->t && v->speed > 0 && v->steps && ++v->moving == 5) {
        v->moving = 0;
        v->cell = v->route[0];
        v->steps--;
        memmove(v->route, v->route + 1, v->steps * sizeof(int));
        if (v->cell == 63)
            note(v, "Destination reached");
    }
}
