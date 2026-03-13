# Makefile for SHM Isolation Kernel Module

obj-m += shm_isolation.o

shm_isolation-objs := shm_pool.o shm_allocator.o shm_api.o shm_device.o \
                      shm_mapping.o shm_access_control.o shm_fault.o shm_isolation-main.o

# 内核源码路径（根据实际情况修改）
KERNELDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

# 默认目标
all:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules

# 清理
clean:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) clean

# 安装模块
install:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules_install

# 加载模块
load:
	sudo insmod shm_isolation.ko

# 卸载模块
unload:
	sudo rmmod shm_isolation

# 查看模块信息
info:
	modinfo shm_isolation.ko

# 查看内核日志
logs:
	sudo dmesg | tail -50

.PHONY: all clean install load unload info logs


