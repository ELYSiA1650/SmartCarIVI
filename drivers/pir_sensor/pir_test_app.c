/*
 * /dev/pir_sensor 命令行验证程序（演示 fasync + SIGIO 异步通知）
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>

struct pir_event_data {
    int state;
    unsigned int count;
};

static int g_fd = -1;

static void sigio_cb(int signum)
{
    struct pir_event_data ev;
    (void)signum;
    if (read(g_fd, &ev, sizeof(ev)) == sizeof(ev)) {
        printf("[SIGIO] PIR state=%d (%s), total_count=%u\n",
               ev.state, ev.state ? "HUMAN_DETECTED" : "CLEAR", ev.count);
        fflush(stdout);
    }
}

int main(void)
{
    int flags;
    g_fd = open("/dev/pir_sensor", O_RDONLY);
    if (g_fd < 0) {
        perror("open /dev/pir_sensor");
        return 1;
    }

    signal(SIGIO, sigio_cb);
    fcntl(g_fd, F_SETOWN, getpid());
    flags = fcntl(g_fd, F_GETFL);
    fcntl(g_fd, F_SETFL, flags | FASYNC);

    printf("Listening for /dev/pir_sensor SIGIO async events (Ctrl+C to exit)...\n");
    while (1) {
        pause();
    }
    close(g_fd);
    return 0;
}
