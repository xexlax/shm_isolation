#!/bin/bash
# 编译脚本：内核模块 + 用户态测试/基准程序
# 用法：在 src 目录下执行 ./build.sh

set -e

cd "$(dirname "$0")"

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
make clean 2>/dev/null || true
make
cd ..

# 编译用户态测试程序
echo "Building userspace test programs..."
cd userspace
gcc -O2 -Wall -o test_alloc test_alloc.c -lpthread
gcc -O2 -Wall -o test_api test_api.c
gcc -O2 -Wall -o benchmark_baseline benchmark_baseline.c -lrt
gcc -O2 -Wall -o bench_perf bench_perf.c -lpthread
# 以下若源文件存在则编译
[ -f test_isolation.c ]    && gcc -O2 -Wall -o test_isolation test_isolation.c -lpthread || true
[ -f test_minimal.c ]      && gcc -O2 -Wall -o test_minimal test_minimal.c || true
[ -f test_redzone_mmap.c ] && gcc -O2 -Wall -o test_redzone_mmap test_redzone_mmap.c || true
[ -f bench_shm_cycles.c ]  && gcc -O2 -Wall -o bench_shm_cycles bench_shm_cycles.c -lpthread || true
cd ..

echo "=== Build Complete ==="
echo ""
echo "To load module: sudo insmod kernel/shm_isolation.ko"
echo "To run tests:  sudo ./test_api.sh  or  sudo ./userspace/test_api"
