/*
 * ELF 1 (i.MX6ULL, Linux 4.1.15) 人体红外感应驱动 (HC-SR501 / PIR)
 * 技术要点：
 *   1. Platform 平台驱动 + 设备树 of_match_table 匹配 ("elf1,smartcar-pir")
 *   2. GPIO 双边沿中断 (IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING)
 *   3. 内核定时器 (struct timer_list) 20ms 电平消抖处理
 *   4. fasync / SIGIO 异步通知：电平变化确认后通过 kill_fasync() 主动通知用户态 Qt/应用
 *   5. miscdevice 自动创建设备节点 /dev/pir_sensor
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
#include <linux/timer.h>
#include <linux/jiffies.h>
#include <linux/fcntl.h>
#include <linux/poll.h>
#include <linux/signal.h>
#include <linux/sched.h>
#include <linux/atomic.h>

#define PIR_DEV_NAME       "pir_sensor"
#define PIR_DEBOUNCE_MS    20

struct pir_event_data {
    int state;            /* 1: 检测到人体靠近, 0: 离开/无人 */
    unsigned int count;   /* 累计触发事件次数 */
};

struct pir_dev {
    int gpio;
    int irq;
    atomic_t state;
    atomic_t trigger_count;
    struct timer_list debounce_timer;
    struct fasync_struct *async_queue;
    struct miscdevice miscdev;
};

static struct pir_dev *g_pir_dev;

/* 内核定时器回调：20ms 消抖后读取稳定电平，通过 SIGIO 异步上报用户态 */
static void pir_debounce_timer_fn(unsigned long arg)
{
    struct pir_dev *dev = (struct pir_dev *)arg;
    int val = gpio_get_value(dev->gpio) ? 1 : 0;
    int old = atomic_read(&dev->state);

    if (val != old) {
        atomic_set(&dev->state, val);
        if (val == 1) {
            atomic_inc(&dev->trigger_count);
        }
        /* fasync / SIGIO 异步通知用户态进程 */
        if (dev->async_queue) {
            kill_fasync(&dev->async_queue, SIGIO, POLL_IN);
        }
        pr_info("[pir_drv] state changed -> %d (count=%d)\n",
                val, atomic_read(&dev->trigger_count));
    }
}

/* GPIO 双边沿中断服务函数：仅刷新内核消抖定时器，快速退出中断上下文 */
static irqreturn_t pir_irq_handler(int irq, void *dev_id)
{
    struct pir_dev *dev = (struct pir_dev *)dev_id;
    mod_timer(&dev->debounce_timer, jiffies + msecs_to_jiffies(PIR_DEBOUNCE_MS));
    return IRQ_HANDLED;
}

static int pir_open(struct inode *inode, struct file *filp)
{
    filp->private_data = g_pir_dev;
    return 0;
}

static ssize_t pir_read(struct file *filp, char __user *buf, size_t cnt, loff_t *offt)
{
    struct pir_dev *dev = (struct pir_dev *)filp->private_data;
    struct pir_event_data data;

    if (cnt < sizeof(data))
        return -EINVAL;

    data.state = atomic_read(&dev->state);
    data.count = (unsigned int)atomic_read(&dev->trigger_count);

    if (copy_to_user(buf, &data, sizeof(data)))
        return -EFAULT;

    return sizeof(data);
}

static int pir_fasync(int fd, struct file *filp, int on)
{
    struct pir_dev *dev = (struct pir_dev *)filp->private_data;
    return fasync_helper(fd, filp, on, &dev->async_queue);
}

static int pir_release(struct inode *inode, struct file *filp)
{
    /* 关闭文件时自动注销 fasync 异步通知节点 */
    return pir_fasync(-1, filp, 0);
}

static const struct file_operations pir_fops = {
    .owner   = THIS_MODULE,
    .open    = pir_open,
    .read    = pir_read,
    .fasync  = pir_fasync,
    .release = pir_release,
};

static int pir_probe(struct platform_device *pdev)
{
    int ret;
    struct pir_dev *dev;

    dev = devm_kzalloc(&pdev->dev, sizeof(*dev), GFP_KERNEL);
    if (!dev)
        return -ENOMEM;

    dev->gpio = of_get_named_gpio(pdev->dev.of_node, "pir-gpios", 0);
    if (!gpio_is_valid(dev->gpio)) {
        dev_err(&pdev->dev, "failed to get pir-gpios from DTS\n");
        return -EINVAL;
    }

    ret = devm_gpio_request_one(&pdev->dev, dev->gpio, GPIOF_IN, "smartcar_pir");
    if (ret) {
        dev_err(&pdev->dev, "failed to request pir gpio %d\n", dev->gpio);
        return ret;
    }

    atomic_set(&dev->state, gpio_get_value(dev->gpio) ? 1 : 0);
    atomic_set(&dev->trigger_count, 0);

    /* Linux 4.1.15 内核定时器初始化 */
    setup_timer(&dev->debounce_timer, pir_debounce_timer_fn, (unsigned long)dev);

    dev->irq = gpio_to_irq(dev->gpio);
    ret = devm_request_irq(&pdev->dev, dev->irq, pir_irq_handler,
                           IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING,
                           "smartcar_pir_irq", dev);
    if (ret) {
        dev_err(&pdev->dev, "failed to request irq %d\n", dev->irq);
        return ret;
    }

    dev->miscdev.minor = MISC_DYNAMIC_MINOR;
    dev->miscdev.name  = PIR_DEV_NAME;
    dev->miscdev.fops  = &pir_fops;

    ret = misc_register(&dev->miscdev);
    if (ret) {
        del_timer_sync(&dev->debounce_timer);
        return ret;
    }

    g_pir_dev = dev;
    platform_set_drvdata(pdev, dev);
    dev_info(&pdev->dev, "smartcar PIR driver probed on gpio=%d irq=%d (/dev/%s)\n",
             dev->gpio, dev->irq, PIR_DEV_NAME);
    return 0;
}

static int pir_remove(struct platform_device *pdev)
{
    struct pir_dev *dev = platform_get_drvdata(pdev);
    del_timer_sync(&dev->debounce_timer);
    misc_deregister(&dev->miscdev);
    g_pir_dev = NULL;
    return 0;
}

static const struct of_device_id pir_of_match[] = {
    { .compatible = "elf1,smartcar-pir" },
    { /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, pir_of_match);

static struct platform_driver pir_driver = {
    .probe  = pir_probe,
    .remove = pir_remove,
    .driver = {
        .name           = "smartcar_pir_drv",
        .of_match_table = pir_of_match,
    },
};

module_platform_driver(pir_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("ELF1 SmartCar IVI");
MODULE_DESCRIPTION("i.MX6ULL PIR Motion Sensor Driver with Dual-Edge IRQ, Timer Debounce & fasync/SIGIO");
