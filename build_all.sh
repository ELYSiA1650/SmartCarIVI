#!/bin/bash
set -e

source /opt/fsl-imx-x11/4.1.15-2.0.0/environment-setup-cortexa7hf-neon-poky-linux-gnueabi

ROOT_DIR="$(cd "$(dirname "$0")" && pwd)"
DEPLOY_DIR="/home/elf/nfs_rootfs/SmartCarIVI"
mkdir -p "$DEPLOY_DIR/standalone" "$DEPLOY_DIR/fonts"

echo "=== [1/5] Cross-compiling Music standalone module ==="
mkdir -p "$ROOT_DIR/build/music"
cd "$ROOT_DIR/build/music"
qmake "$ROOT_DIR/modules/music/standalone/music_standalone.pro"
make -j$(nproc)
cp -f music_standalone "$DEPLOY_DIR/standalone/"

echo "=== [2/5] Cross-compiling Navigation standalone module ==="
mkdir -p "$ROOT_DIR/build/navigation"
cd "$ROOT_DIR/build/navigation"
qmake "$ROOT_DIR/modules/navigation/standalone/navigation_standalone.pro"
make -j$(nproc)
cp -f navigation_standalone "$DEPLOY_DIR/standalone/"

echo "=== [3/5] Cross-compiling Video standalone module ==="
mkdir -p "$ROOT_DIR/build/video"
cd "$ROOT_DIR/build/video"
qmake "$ROOT_DIR/modules/video/standalone/video_standalone.pro"
make -j$(nproc)
cp -f video_standalone "$DEPLOY_DIR/standalone/"

echo "=== [4/5] Cross-compiling Vehicle standalone module ==="
mkdir -p "$ROOT_DIR/build/vehicle"
cd "$ROOT_DIR/build/vehicle"
qmake "$ROOT_DIR/modules/vehicle/standalone/vehicle_standalone.pro"
make -j$(nproc)
cp -f vehicle_standalone "$DEPLOY_DIR/standalone/"

echo "=== [5/6] Cross-compiling Camera (USB V4L2) standalone module ==="
mkdir -p "$ROOT_DIR/build/camera"
cd "$ROOT_DIR/build/camera"
qmake "$ROOT_DIR/modules/camera/standalone/camera_standalone.pro"
make -j$(nproc)
cp -f camera_standalone "$DEPLOY_DIR/standalone/"

echo "=== [6/8] Cross-compiling Radar (Kalman) & PIR (SIGIO) standalone module ==="
mkdir -p "$ROOT_DIR/build/security_radar"
cd "$ROOT_DIR/build/security_radar"
qmake "$ROOT_DIR/modules/security_radar/standalone/security_radar_standalone.pro"
make -j$(nproc)
cp -f security_radar_standalone "$DEPLOY_DIR/standalone/"

echo "=== [7/8] Cross-compiling Thermal & Fire Alarm standalone module ==="
mkdir -p "$ROOT_DIR/build/thermal_alarm"
cd "$ROOT_DIR/build/thermal_alarm"
qmake "$ROOT_DIR/modules/thermal_alarm/standalone/thermal_alarm_standalone.pro"
make -j$(nproc)
cp -f thermal_alarm_standalone "$DEPLOY_DIR/standalone/"

echo "=== [8/8] Cross-compiling Integrated SmartCarIVI App & CLI driver test apps ==="
mkdir -p "$DEPLOY_DIR/tools"
$CC "$ROOT_DIR/drivers/pir_sensor/pir_test_app.c" -o "$DEPLOY_DIR/tools/pir_test_app"
$CC "$ROOT_DIR/drivers/hcsr04/hcsr04_test_app.c" -lm -o "$DEPLOY_DIR/tools/hcsr04_test_app"
cp -f "$ROOT_DIR/scripts/start_mjpg_streamer.sh" "$ROOT_DIR/scripts/frpc.ini" "$DEPLOY_DIR/tools/"
chmod +x "$DEPLOY_DIR/tools/start_mjpg_streamer.sh"
mkdir -p "$ROOT_DIR/build/app"
cd "$ROOT_DIR/build/app"
qmake "$ROOT_DIR/SmartCarIVI.pro"
make -j$(nproc)
cp -f SmartCarIVI "$DEPLOY_DIR/"

# 拷贝中文字体，确保开发板 4.3 寸屏正常渲染中文
if [ -f /usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf ]; then
    cp -f /usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf "$DEPLOY_DIR/fonts/"
fi

# 生成开发板一键启动脚本
cat << 'EOF' > "$DEPLOY_DIR/run_ivi.sh"
#!/bin/sh
export DISPLAY=:0.0
DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR"
chmod +x ./SmartCarIVI ./standalone/* 2>/dev/null
exec ./SmartCarIVI "$@"
EOF
chmod +x "$DEPLOY_DIR/run_ivi.sh"

# 生成 USB 摄像头检测与初始化脚本
cat << 'EOF' > "$DEPLOY_DIR/init_usb_camera.sh"
#!/bin/sh
echo "=== 1. 检查 USB 设备列表 (lsusb) ==="
lsusb
echo ""
echo "=== 2. 检查 UVC 驱动模块 ==="
lsmod | grep -i uvc || echo "(uvcvideo 通常已内置进 ELF1 内核，无需额外 insmod)"
modprobe uvcvideo 2>/dev/null || true
echo ""
echo "=== 3. 检查 /dev/video* 视频节点 ==="
ls -l /dev/video* 2>/dev/null
echo ""
USB_DEV=""
for d in /dev/video2 /dev/video3 /dev/video4; do
    if [ -c "$d" ]; then
        USB_DEV="$d"
        break
    fi
done
if [ -n "$USB_DEV" ]; then
    echo ">>> 检测到 USB 摄像头节点: $USB_DEV"
    if command -v elf1_cmd_luvcview >/dev/null 2>&1; then
        echo "=== 4. 查询摄像头支持的格式与分辨率 ==="
        elf1_cmd_luvcview -d "$USB_DEV" -L | head -n 30
    fi
    echo ""
    echo ">>> 初始化完成！现在可以直接运行车载程序或独立摄像头测试："
    echo "    export DISPLAY=:0.0"
    echo "    /mnt/SmartCarIVI/standalone/camera_standalone"
    echo "    或 /mnt/SmartCarIVI/run_ivi.sh  -> 点击左侧「倒车影像」"
else
    echo ">>> 未检测到 /dev/video2+ USB 摄像头节点！"
    echo "    请确认："
    echo "    1) 摄像头已插到 ELF1 主板的 USB HOST 接口（非 OTG 口）"
    echo "    2) 摄像头为标准免驱 UVC 协议摄像头"
    echo "    3) 插好后重新运行 ./init_usb_camera.sh"
fi
EOF
chmod +x "$DEPLOY_DIR/init_usb_camera.sh"

echo "=== BUILD & DEPLOY SUMMARY ==="
ls -lh "$DEPLOY_DIR" "$DEPLOY_DIR/standalone" "$DEPLOY_DIR/fonts"
file "$DEPLOY_DIR/SmartCarIVI"
