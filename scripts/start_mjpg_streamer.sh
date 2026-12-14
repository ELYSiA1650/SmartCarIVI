#!/bin/sh
# 方式 1：使用外部标准 mjpg_streamer 推流（若开发板已交叉编译安装 mjpg_streamer）
# 方式 2：若未安装 mjpg_streamer，可直接运行 SmartCarIVI -> 「倒车影像」-> 点「远程推流:8080」
#         内置基于 QTcpServer 的 HTTP MJPEG 推流服务器，浏览器访问 http://192.168.0.232:8080/

DEV="${1:-/dev/video2}"
PORT="${2:-8080}"

if command -v mjpg_streamer >/dev/null 2>&1; then
    echo "Starting mjpg_streamer on $DEV port $PORT ..."
    mjpg_streamer \
        -i "input_uvc.so -d $DEV -r 640x480 -f 20" \
        -o "output_http.so -p $PORT -w /usr/local/share/mjpg-streamer/www"
else
    echo "mjpg_streamer 未安装。请直接运行 /mnt/SmartCarIVI/run_ivi.sh 并在「倒车影像」页点击「远程推流:8080」即可用内置 MJPEG 推流服务！"
fi
