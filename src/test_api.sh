#!/bin/bash
# API测试脚本

set -e

echo "=== SHM API Test Script ==="
echo ""

# 检查是否以root权限运行
if [ "$EUID" -ne 0 ]; then 
    echo "错误: 此脚本需要root权限"
    echo "请使用: sudo $0"
    exit 1
fi

# 检查模块是否已加载
if ! lsmod | grep -q shm_isolation; then
    echo "错误: 内核模块未加载"
    echo "请先运行: sudo insmod kernel/shm_isolation.ko"
    exit 1
fi

# 检查设备文件是否存在
if [ ! -c /dev/shm_isolation ]; then
    echo "错误: 设备文件不存在: /dev/shm_isolation"
    echo "请检查内核模块是否正确加载"
    exit 1
fi

# 检查测试程序是否存在
if [ ! -f "userspace/test_api" ]; then
    echo "错误: 测试程序不存在"
    echo "请先运行: ./build.sh"
    exit 1
fi

echo "设备文件: /dev/shm_isolation"
echo "运行测试程序..."
echo ""

# 运行测试
./userspace/test_api

echo ""
echo "=== 查看内核日志 ==="
dmesg | tail -20

echo ""
echo "测试完成！"

