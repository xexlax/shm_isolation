#!/bin/bash
# 加载内核模块并运行测试的脚本

set -e

echo "=== SHM Isolation Module - Load and Test Script ==="
echo ""

# 检查是否以root权限运行
if [ "$EUID" -ne 0 ]; then 
    echo "错误: 此脚本需要root权限"
    echo "请使用: sudo $0"
    exit 1
fi

# 检查模块文件是否存在
if [ ! -f "kernel/shm_isolation.ko" ]; then
    echo "错误: 内核模块文件不存在"
    echo "请先运行: ./build.sh"
    exit 1
fi

# 检查模块是否已加载
if lsmod | grep -q shm_isolation; then
    echo "模块已加载，先卸载..."
    rmmod shm_isolation || true
    sleep 1
fi

# 加载模块
echo "正在加载内核模块..."
insmod kernel/shm_isolation.ko

if [ $? -eq 0 ]; then
    echo "✓ 模块加载成功"
else
    echo "✗ 模块加载失败"
    exit 1
fi

# 显示模块信息
echo ""
echo "=== 模块信息 ==="
lsmod | grep shm_isolation
echo ""

# 显示内核日志
echo "=== 内核日志（最近20行） ==="
dmesg | tail -20
echo ""

# 运行测试程序
echo "=== 运行测试程序 ==="
echo ""

if [ -f "userspace/test_alloc" ]; then
    echo "运行性能测试..."
    echo "（注意：当前使用占位函数，实际功能需要完整实现）"
    ./userspace/test_alloc 2>&1 | head -30
    echo ""
fi

if [ -f "userspace/test_isolation" ]; then
    echo "运行隔离性测试..."
    echo "（注意：当前使用占位函数，实际功能需要完整实现）"
    timeout 10 ./userspace/test_isolation 2>&1
    echo ""
fi

echo "=== 测试完成 ==="
echo ""
echo "要卸载模块，请运行: sudo rmmod shm_isolation"
echo "要查看内核日志，请运行: dmesg | tail -50"

