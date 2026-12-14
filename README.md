# SmartCarIVI：基于 i.MX6ULL 的嵌入式 Linux 智能车载交互系统

[![Platform](https://img.shields.io/badge/Platform-NXP%20i.MX6ULL%20(ARM%20Cortex--A7)-blue)](#)
[![OS](https://img.shields.io/badge/Linux-4.1.15-green)](#)
[![UI](https://img.shields.io/badge/Qt-5.6.2%20(800x480)-brightgreen)](#)
[![License](https://img.shields.io/badge/License-MIT-orange)](LICENSE)

面向 **ELF 1（NXP i.MX6ULL, ARM Cortex-A7, Linux 4.1.15, Qt 5.6.2, 4.3 寸 800×480 电容触摸屏）** 开发的模块化嵌入式 Linux 智能车载交互系统。

全栈覆盖 **Linux 设备树（DTS）适配 → 自定义字符设备驱动（GPIO 双边沿中断 / 内核定时器 / `fasync` 异步通知）→ V4L2 USB 摄像头零拷贝采集与 `:8080` MJPEG 远程视频推流 → 一维卡尔曼滤波超声波测距 → Qt 5 模块化车载 HMI 协同联调**。

---

## 一、系统总体架构

```mermaid
flowchart TB
    subgraph QtApp["Qt 5.6.2 模块化车载交互界面 (800×480)"]
        Shell["MainWindow 主壳 + 状态栏 + 左侧 Dock"]
        M1["倒车影像 V4L2 + :8080 MJPEG 推流"]
        M2["安防与雷达 (PIR 异步报警 + HC-SR04 卡尔曼滤波)"]
        M3["温度与防火报警 (I2C AHT20 高温/起火联动)"]
        M4["本地音乐 / 视频播放 (mplayer + ALSA)"]
        M5["离线矢量导航 & 车控数字仪表 (LED/PWM/背光)"]
        Shell --- M1 & M2 & M3 & M4 & M5
    end

    subgraph Kernel["Linux 4.1.15 内核层与设备树"]
        D1["pir_drv.ko<br/>GPIO 双边沿中断 + 定时消抖 + fasync/SIGIO"]
        D2["hcsr04_drv.ko<br/>Trig 触发 + Echo 双边沿脉宽 + wait_event 超时"]
        D3["UVC / V4L2 驱动 (/dev/video*)<br/>mmap 零拷贝帧缓冲队列"]
        D4["I2C AHT20 / PWM / LED / ALSA / DTS"]
    end

    M1 <--> D3
    M2 <--> D1 & D2
    M3 & M4 & M5 <--> D4
```

---

## 二、核心技术亮点

1. **Linux 4.1.15 自定义字符设备驱动与设备树**：
   - `dts/imx6ull-elf1-smartcar.dtsi`：声明 PIR 红外与 HC-SR04 超声波 GPIO 复用与引脚节点，合并编译至 `imx6ull-elf1-emmc.dtb`。
   - `drivers/pir_sensor/pir_drv.c`（`pir_drv.ko`）：采用 GPIO 双边沿中断 + 内核定时器消抖，通过 **`fasync` / `SIGIO`** 异步通知机制第一时间上报人体闯入事件至用户态。
   - `drivers/hcsr04/hcsr04_drv.c`（`hcsr04_drv.ko`）：通过 GPIO 输出 10us Trig 脉冲，Echo 双边沿中断采集回波高电平脉宽，结合 **`wait_event_interruptible_timeout` + `wake_up`** 实现安全阻塞等待与超时防护。
2. **V4L2 倒车影像优化与远程视频推流**：
   - `modules/camera/v4l2_camera.cpp`：直接调用 V4L2 用户态 `ioctl` 完成 USB 摄像头初始化、MJPEG 格式配置、`mmap` 零拷贝帧队列（`VIDIOC_QBUF/DQBUF`）采集与本地拍照。
   - `modules/camera/mjpeg_server.cpp`：内置轻量 `:8080` MJPEG HTTP 推流服务，并支持 `frpc`（`scripts/frpc.ini`）内网穿透远程实时预览。
3. **卡尔曼滤波测距与防火安全预警**：
   - `modules/security_radar/kalman_filter.cpp`：对 HC-SR04 原始测距引入一维卡尔曼滤波平滑数据抖动，平均相对误差由 **4.7%** 降低至 **1.6%**。
   - `modules/thermal_alarm/thermal_monitor.cpp`：实时监测 I2C AHT20 车内温湿度与升温速率，异常高温或起火风险自动联动板载 PWM 蜂鸣器与 LED 声光报警。
4. **插件化分装工程架构**：
   - 7 大功能模块均继承统一基类 `CarModuleWidget`（`core/car_module.h`），既可通过 `.pri` 一行集成进整车程序 `SmartCarIVI`，也可通过各模块 `standalone/` 独立编译验证。

---

## 三、工程目录结构

```text
SmartCarIVI/
├── app/                          # 整车中控主壳（800×480 状态栏、Dock、首页）
├── core/                         # 公共模块基类、车载暗色主题、ELF 1 硬件抽象层 (HAL)
├── modules/
│   ├── camera/                   # V4L2 USB 倒车影像、本地拍照与 :8080 MJPEG 推流
│   ├── security_radar/           # PIR fasync 红外安防 + HC-SR04 卡尔曼滤波防撞雷达
│   ├── thermal_alarm/            # AHT20 车内温度监控与高温/起火声光报警
│   ├── music/                    # 音乐播放器（mplayer -slave + ALSA amixer）
│   ├── video/                    # 本地视频播放器（mplayer -wid 嵌入式窗口播放）
│   ├── navigation/               # 离线矢量导航画布与模拟行驶（预留 GPS NMEA 接口）
│   └── vehicle/                  # 数字仪表盘与板载 LED/PWM/LCD 背光控制
├── drivers/
│   ├── Makefile                  # Linux 4.1.15 内核模块交叉编译 Makefile
│   ├── pir_sensor/               # pir_drv.c 内核驱动 + pir_test_app.c 测试程序
│   └── hcsr04/                   # hcsr04_drv.c 内核驱动 + hcsr04_test_app.c 测试程序
├── dts/                          # imx6ull-elf1-smartcar.dtsi 设备树片段
├── scripts/                      # mjpg-streamer 启动脚本与 frpc 内网穿透配置模板
├── SmartCarIVI.pro               # Qt 整车集成主工程
└── build_all.sh                  # Ubuntu 一键交叉编译并部署至 NFS 脚本
```

---

## 四、交叉编译与开发板运行

### 1. 编译 Qt 整车程序（Ubuntu 交叉编译环境）
```bash
source /opt/fsl-imx-x11/4.1.15-2.0.0/environment-setup-cortexa7hf-neon-poky-linux-gnueabi
./build_all.sh
```

### 2. 编译 Linux 4.1.15 内核驱动模块
```bash
cd drivers
make KERNELDIR=/home/elf/work/linux-4.1.15-elf1
```

### 3. 开发板（ELF 1）加载驱动并启动
```bash
insmod pir_drv.ko
insmod hcsr04_drv.ko
mount -t nfs -o nolock,vers=3 192.168.0.51:/home/elf/nfs_rootfs /mnt
cd /mnt/SmartCarIVI && ./run_ivi.sh
```

---

## 五、开源协议

本项目基于 [MIT License](LICENSE) 开源。
