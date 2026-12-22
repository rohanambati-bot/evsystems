#include "ev.h"
#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <sys/wait.h>
static int ticks[2][2], data[2], udp[2];
static pid_t kids[2];
static bool transfer(int fd, void *p, size_t n, bool writing) {
    while (n) {
        ssize_t k = writing ? write(fd, p, n) : read(fd, p, n);
        if (k < 0 && errno == EINTR && !quitting)
            continue;
        if (k <= 0)
            return false;
        p = (char *)p + k;
        n -= k;
    }
    return true;
}
static void worker(int i) {
    signal(SIGTERM, SIG_DFL);
    signal(SIGINT, SIG_IGN);
    close(ticks[0][1]);
    close(ticks[1][1]);
    close(ticks[1 - i][0]);
    close(data[0]);
    close(udp[0]);
    close(i ? data[1] : udp[1]);
    int t;
    while (transfer(ticks[i][0], &t, sizeof t, false)) {
        if (i) {
            send_reports(udp[1], t);
            if (send(udp[1], "", 0, 0) != 0)
                _exit(2);
        } else {
            sensor_tick(data[1], t);
            uint8_t end[12] = {0};
            if (!transfer(data[1], end, sizeof end, true))
                _exit(2);
        }
    }
    _exit(0);
}
void stop_workers(void) {
    for (int i = 0; i < 2; i++)
        if (kids[i] > 0) {
            close(ticks[i][1]);
            kill(kids[i], SIGTERM);
            while (waitpid(kids[i], NULL, 0) < 0 && errno == EINTR) {
            }
            kids[i] = 0;
        }
}
void start_workers(void) {
    struct sockaddr_in addr[2];
    socklen_t len = sizeof addr[0];
    if (pipe(data))
        die("pipe");
    for (int i = 0; i < 2; i++) {
        addr[i] =
            (struct sockaddr_in){.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
        udp[i] = socket(AF_INET, SOCK_DGRAM, 0);
        if (pipe(ticks[i]) || udp[i] < 0 || bind(udp[i], (void *)&addr[i], len) ||
            getsockname(udp[i], (void *)&addr[i], &len))
            die("IPC");
    }
    atexit(stop_workers);
    for (int i = 0; i < 2; i++)
        if (connect(udp[i], (void *)&addr[1 - i], len))
            die("UDP");
    for (int i = 0; i < 2; i++) {
        kids[i] = fork();
        if (kids[i] < 0)
            die("fork");
        if (!kids[i])
            worker(i);
    }
    close(ticks[0][0]);
    close(ticks[1][0]);
    close(data[1]);
    close(udp[1]);
}
bool exchange(Car *v) {
    memset(v->counts, 0, sizeof v->counts);
    for (int i = 0; i < 2; i++) {
        if (i)
            assess(v);
        if (!transfer(ticks[i][1], &v->t, sizeof v->t, true))
            return false;
        struct pollfd fd = {i ? udp[0] : data[0], POLLIN, 0};
        for (;;) {
            if (quitting || poll(&fd, 1, 3000) <= 0)
                return false;
            unsigned char buf[128];
            if (!i) {
                if (!transfer(fd.fd, buf, 12, false))
                    return false;
                if (!buf[0] && !buf[1])
                    break;
                receive_frame(v, buf);
            } else {
                ssize_t n = recv(fd.fd, buf, sizeof buf, 0);
                if (n < 0)
                    return false;
                if (!n)
                    break;
                verify(v, buf, n);
            }
        }
    }
    return true;
}
