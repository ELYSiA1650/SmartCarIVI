# ELF 1 (Linux-4.1.15) 内核模块编译 Makefile
# 使用前先设置交叉编译环境并指定内核源码路径 KERNELDIR：
#   . /opt/fsl-imx-x11/4.1.15-2.0.0/environment-setup-cortexa7hf-neon-poky-linux-gnueabi
#   make KERNELDIR=/home/elf/work/linux-4.1.15-elf1

KERNELDIR ?= /home/elf/work/linux-4.1.15-elf1
CURRENT_PATH := $(shell pwd)

obj-m := pir_sensor/pir_drv.o hcsr04/hcsr04_drv.o

all:
	$(MAKE) ARCH=arm CROSS_COMPILE=arm-poky-linux-gnueabi- -C $(KERNELDIR) M=$(CURRENT_PATH) modules

clean:
	$(MAKE) ARCH=arm CROSS_COMPILE=arm-poky-linux-gnueabi- -C $(KERNELDIR) M=$(CURRENT_PATH) clean
