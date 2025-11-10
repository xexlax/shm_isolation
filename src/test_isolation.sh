#!/bin/bash
# 进程间内存隔离测试脚本

set -e

echo "=== SHM Process Isolation Test ==="

# 检查模块是否已加载
if ! lsmod | grep -q shm_isolation; then
    echo "Loading kernel module..."
    sudo insmod kernel/shm_isolation.ko
    sleep 1
fi

# 检查设备文件是否存在
if [ ! -e /dev/shm_isolation ]; then
    echo "Error: /dev/shm_isolation not found"
    exit 1
fi

# 运行测试
echo ""
echo "Running isolation tests..."
cd userspace

# 运行所有测试
./test_isolation

# 或者运行特定测试
# ./test_isolation 1  # 测试1: 单进程单seed
# ./test_isolation 2  # 测试2: 单进程多seed
# ./test_isolation 3  # 测试3: 进程隔离
# ./test_isolation 4  # 测试4: 共享seed访问
# ./test_isolation 5  # 测试5: 非法subslot访问

cd ..

echo ""
echo "=== Test Complete ==="

