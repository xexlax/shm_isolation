#!/bin/bash
# 编译脚本

set -e

echo "=== Building SHM Isolation Module ==="

# 检查内核头文件
if [ ! -d /lib/modules/$(uname -r)/build ]; then
    echo "Error: Kernel headers not found"
    echo "Please install: sudo apt-get install linux-headers-$(uname -r)"
    exit 1
fi

# 编译内核模块
echo "Building kernel module..."
cd kernel
make clean
make
cd ..

# 编译用户态测试程序
echo "Building userspace test programs..."
cd userspace
gcc -O2 -Wall -o test_alloc test_alloc.c -lpthread
gcc -O2 -Wall -o test_isolation test_isolation.c -lpthread
gcc -O2 -Wall -o test_api test_api.c
gcc -O2 -Wall -o benchmark_baseline benchmark_baseline.c -lrt
gcc -O2 -Wall -o bench_perf bench_perf.c -lpthread
cd ..

echo "=== Build Complete ==="
echo ""
echo "To load module: sudo insmod kernel/shm_isolation.ko"
echo "To run tests: ./userspace/test_alloc"
