/*
 * /dev/hcsr04 命令行验证程序（含一维卡尔曼滤波对比输出）
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <math.h>

struct hcsr04_result {
    unsigned int pulse_us;
    unsigned int distance_mm;
    int valid;
};

int main(void)
{
    int fd = open("/dev/hcsr04", O_RDONLY);
    if (fd < 0) {
        perror("open /dev/hcsr04");
        return 1;
    }

    float q = 0.08f, r = 2.4f, x = 0.0f, p = 1.0f;
    int inited = 0;

    printf("Reading /dev/hcsr04 with 1D Kalman Filter (Ctrl+C to exit)...\n");
    while (1) {
        struct hcsr04_result res;
        if (read(fd, &res, sizeof(res)) == sizeof(res) && res.valid) {
            float raw_cm = res.distance_mm / 10.0f;
            if (!inited) {
                x = raw_cm;
                inited = 1;
            } else {
                float p_pred = p + q;
                float k = p_pred / (p_pred + r);
                x = x + k * (raw_cm - x);
                p = (1.0f - k) * p_pred;
            }
            printf("pulse=%5u us | raw=%6.1f cm | kalman=%6.1f cm\n",
                   res.pulse_us, raw_cm, x);
        } else {
            printf("timeout / out-of-range\n");
        }
        usleep(200000);
    }

    close(fd);
    return 0;
}
