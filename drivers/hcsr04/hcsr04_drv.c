/*
 * ELF 1 (i.MX6ULL, Linux 4.1.15) HC-SR04 超声波测距驱动
 * 技术要点：
 *   1. Platform 驱动 + 设备树匹配 ("elf1,smartcar-hcsr04")
 *   2. GPIO 控制 Trig 输出 15us 高电平触发脉冲
 *   3. Echo 双边沿中断：上升沿记录高精度内核时间 ktime_get()，下降沿计算回波脉宽 (us)
 *   4. wait_event_interruptible_timeout + wake_up_interruptible 实现测距等待与超时保护
 *   5. miscdevice 自动创建设备节点 /dev/hcsr04，用户态 read() 返回原始回波微秒数与毫米距离
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/platform_device.h>
#include <linux/miscdevice.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/gpio.h>
#include <linux/interrupt.h>
#include <linux/delay.h>
#include <linux/ktime.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/mutex.h>

#define HCSR04_DEV_NAME     "hcsr04"
#define HCSR04_TIMEOUT_MS   45   /* 超声波最大有效回波约 38ms（~6.5m），设 45ms 超时保护 */

struct hcsr04_result {
    unsigned int pulse_us;     /* 原始回波脉宽 (us) */
    unsigned int distance_mm;  /* 原始换算距离 (mm): pulse_us * 170 / 1000 */
    int valid;                 /* 1: 有效回波, 0: 超时/超量程 */
};

struct hcsr04_dev {
    int trig_gpio;
    int echo_gpio;
    int echo_irq;

    ktime_t rise_time;
    s64 pulse_us;
    int measuring;
    int echo_done;

    wait_queue_head_t waitq;
    struct mutex lock;
    struct miscdevice miscdev;
};

static struct hcsr04_dev *g_hcsr04_dev;

/* Echo 引脚双边沿中断：上升沿计时开始，下降沿计算脉宽并唤醒等待队列 */
static irqreturn_t hcsr04_echo_irq(int irq, void *dev_id)
{
    struct hcsr04_dev *dev = (struct hcsr04_dev *)dev_id;
    int val = gpio_get_value(dev->echo_gpio);

    if (!dev->measuring)
        return IRQ_HANDLED;

    if (val) {
        dev->rise_time = ktime_get();
    } else {
        ktime_t fall_time = ktime_get();
        dev->pulse_us = ktime_us_delta(fall_time, dev->rise_time);
        dev->measuring = 0;
        dev->echo_done = 1;
        wake_up_interruptible(&dev->waitq);
    }

    return IRQ_HANDLED;
}

static int hcsr04_open(struct inode *inode, struct file *filp)
{
    filp->private_data = g_hcsr04_dev;
    return 0;
}

static ssize_t hcsr04_read(struct file *filp, char __user *buf, size_t cnt, loff_t *offt)
{
    struct hcsr04_dev *dev = (struct hcsr04_dev *)filp->private_data;
    struct hcsr04_result res;
    long wait_ret;

    if (cnt < sizeof(res))
        return -EINVAL;

    if (mutex_lock_interruptible(&dev->lock))
        return -ERESTARTSYS;

    dev->pulse_us = 0;
    dev->echo_done = 0;
    dev->measuring = 1;

    /* 1. Trig 输出 >=10us 高电平脉冲触发测距 */
    gpio_set_value(dev->trig_gpio, 0);
    udelay(2);
    gpio_set_value(dev->trig_gpio, 1);
    udelay(15);
    gpio_set_value(dev->trig_gpio, 0);

    /* 2. 休眠等待 Echo 下降沿唤醒或 45ms 超时 */
    wait_ret = wait_event_interruptible_timeout(
        dev->waitq,
        dev->echo_done != 0,
        msecs_to_jiffies(HCSR04_TIMEOUT_MS));

    dev->measuring = 0;

    if (wait_ret > 0 && dev->pulse_us >= 100 && dev->pulse_us <= 38000) {
        u32 us = (u32)dev->pulse_us;
        res.pulse_us = us;
        /* 声速 340m/s -> 往返距离 mm = pulse_us * 170 / 1000（32位整除，避免 ARM 内核 64 位除法符号缺失） */
        res.distance_mm = (us * 170U) / 1000U;
        res.valid = 1;
    } else {
        res.pulse_us = 0;
        res.distance_mm = 0;
        res.valid = 0;
    }

    mutex_unlock(&dev->lock);

    if (copy_to_user(buf, &res, sizeof(res)))
        return -EFAULT;

    return sizeof(res);
}

static const struct file_operations hcsr04_fops = {
    .owner = THIS_MODULE,
    .open  = hcsr04_open,
    .read  = hcsr04_read,
};

static int hcsr04_probe(struct platform_device *pdev)
{
    int ret;
    struct hcsr04_dev *dev;

    dev = devm_kzalloc(&pdev->dev, sizeof(*dev), GFP_KERNEL);
    if (!dev)
        return -ENOMEM;

    dev->trig_gpio = of_get_named_gpio(pdev->dev.of_node, "trig-gpios", 0);
    dev->echo_gpio = of_get_named_gpio(pdev->dev.of_node, "echo-gpios", 0);
    if (!gpio_is_valid(dev->trig_gpio) || !gpio_is_valid(dev->echo_gpio)) {
        dev_err(&pdev->dev, "invalid trig/echo gpios in DTS\n");
        return -EINVAL;
    }

    ret = devm_gpio_request_one(&pdev->dev, dev->trig_gpio, GPIOF_OUT_INIT_LOW, "hcsr04_trig");
    if (ret) return ret;

    ret = devm_gpio_request_one(&pdev->dev, dev->echo_gpio, GPIOF_IN, "hcsr04_echo");
    if (ret) return ret;

    init_waitqueue_head(&dev->waitq);
    mutex_init(&dev->lock);

    dev->echo_irq = gpio_to_irq(dev->echo_gpio);
    ret = devm_request_irq(&pdev->dev, dev->echo_irq, hcsr04_echo_irq,
                           IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING,
                           "hcsr04_echo_irq", dev);
    if (ret) {
        dev_err(&pdev->dev, "failed to request echo irq %d\n", dev->echo_irq);
        return ret;
    }

    dev->miscdev.minor = MISC_DYNAMIC_MINOR;
    dev->miscdev.name  = HCSR04_DEV_NAME;
    dev->miscdev.fops  = &hcsr04_fops;

    ret = misc_register(&dev->miscdev);
    if (ret) return ret;

    g_hcsr04_dev = dev;
    platform_set_drvdata(pdev, dev);
    dev_info(&pdev->dev, "smartcar HC-SR04 probed: trig=%d echo=%d irq=%d (/dev/%s)\n",
             dev->trig_gpio, dev->echo_gpio, dev->echo_irq, HCSR04_DEV_NAME);
    return 0;
}

static int hcsr04_remove(struct platform_device *pdev)
{
    struct hcsr04_dev *dev = platform_get_drvdata(pdev);
    misc_deregister(&dev->miscdev);
    g_hcsr04_dev = NULL;
    return 0;
}

static const struct of_device_id hcsr04_of_match[] = {
    { .compatible = "elf1,smartcar-hcsr04" },
    { /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, hcsr04_of_match);

static struct platform_driver hcsr04_driver = {
    .probe  = hcsr04_probe,
    .remove = hcsr04_remove,
    .driver = {
        .name           = "smartcar_hcsr04_drv",
        .of_match_table = hcsr04_of_match,
    },
};

module_platform_driver(hcsr04_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("ELF1 SmartCar IVI");
MODULE_DESCRIPTION("i.MX6ULL HC-SR04 Ultrasonic Distance Driver with Dual-Edge IRQ & WaitQueue Timeout");
