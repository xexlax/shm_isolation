#!/bin/bash
# 环境检查脚本

echo "=== SHM 测试环境检查 ==="
echo ""

# 检查编译产物
echo "1. 检查编译产物..."
if [ -f "kernel/shm_isolation.ko" ]; then
    echo "   ✓ 内核模块: kernel/shm_isolation.ko"
    ls -lh kernel/shm_isolation.ko | awk '{print "      大小: " $5}'
else
    echo "   ✗ 内核模块不存在，请运行: ./build.sh"
fi

if [ -f "userspace/test_api" ]; then
    echo "   ✓ 测试程序: userspace/test_api"
    ls -lh userspace/test_api | awk '{print "      大小: " $5}'
else
    echo "   ✗ 测试程序不存在，请运行: ./build.sh"
fi

echo ""

# 检查模块加载状态
echo "2. 检查模块加载状态..."
if lsmod | grep -q shm_isolation; then
    echo "   ✓ 模块已加载"
    lsmod | grep shm_isolation
else
    echo "   ✗ 模块未加载"
    echo "     请运行: sudo insmod kernel/shm_isolation.ko"
fi

echo ""

# 检查设备文件
echo "3. 检查设备文件..."
if [ -c /dev/shm_isolation ]; then
    echo "   ✓ 设备文件存在: /dev/shm_isolation"
    ls -l /dev/shm_isolation
else
    echo "   ✗ 设备文件不存在: /dev/shm_isolation"
    echo "     模块加载后会自动创建此文件"
fi

echo ""

# 检查权限
echo "4. 检查当前用户权限..."
if [ "$EUID" -eq 0 ]; then
    echo "   ✓ 当前以root权限运行"
else
    echo "   ⚠ 当前不是root用户"
    echo "     运行测试需要: sudo ./test_api.sh"
fi

echo ""

# 总结
echo "=== 环境检查完成 ==="
echo ""
if [ -f "kernel/shm_isolation.ko" ] && [ -f "userspace/test_api" ]; then
    if lsmod | grep -q shm_isolation && [ -c /dev/shm_isolation ]; then
        if [ "$EUID" -eq 0 ]; then
            echo "✓ 环境就绪，可以运行测试:"
            echo "  ./userspace/test_api"
        else
            echo "✓ 环境就绪，请使用sudo运行测试:"
            echo "  sudo ./test_api.sh"
        fi
    else
        echo "⚠ 请先加载模块:"
        echo "  sudo insmod kernel/shm_isolation.ko"
    fi
else
    echo "⚠ 请先编译项目:"
    echo "  ./build.sh"
fi

