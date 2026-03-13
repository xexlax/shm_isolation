#!/bin/bash
# RedZone 与 mmap 缺页测试脚本

set -e

echo "=== SHM RedZone / mmap fault test ==="
echo ""

if [ "$EUID" -ne 0 ]; then
    echo "错误: 需要 root 权限，请使用: sudo $0"
    exit 1
fi

if ! lsmod | grep -q shm_isolation; then
    echo "错误: 内核模块未加载"
    echo "请先运行: sudo insmod kernel/shm_isolation.ko"
    exit 1
fi

if [ ! -c /dev/shm_isolation ]; then
    echo "错误: 设备不存在 /dev/shm_isolation"
    exit 1
fi

if [ ! -f "userspace/test_redzone_mmap" ]; then
    echo "错误: 测试程序不存在，请先运行: ./build.sh"
    exit 1
fi

./userspace/test_redzone_mmap
ret=$?

echo ""
echo "=== 内核日志 (dmesg | tail -15) ==="
dmesg | tail -15

[ $ret -eq 0 ] && echo "" && echo "RedZone 测试通过。" || exit $ret
