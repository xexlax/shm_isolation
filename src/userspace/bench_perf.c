/*
 * 高性能与基准测试工具
 * 用于验证：
 * 1. 分配/释放延迟 (Cycles)
 * 2. 内存访问带宽与延迟损耗
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <sched.h>
#include <x86intrin.h> /* For __rdtsc() */

/* IOCTL Definitions (Keep in sync with kernel) */
#define SHM_IOC_MAGIC 'S'
#define SHM_IOC_REQUEST_SLOT     _IOWR(SHM_IOC_MAGIC, 1, struct shm_slot_info)
#define SHM_IOC_RELEASE_SLOT     _IOW(SHM_IOC_MAGIC, 4, struct shm_slot_release)
#define SHM_IOC_REGISTER_SEED    _IOW(SHM_IOC_MAGIC, 6, struct shm_seed_register)
#define SHM_IOC_UNREGISTER_SEED  _IOW(SHM_IOC_MAGIC, 7, struct shm_seed_register)
#define SHM_IOC_GET_SUBSLOT_ADDR _IOWR(SHM_IOC_MAGIC, 2, struct shm_subslot_req)

struct shm_slot_info {
    uint64_t sbase;
    uint64_t sseed;
    uint32_t idx;
    uint32_t subslot_size;
    uint32_t num_sublots;
};

struct shm_slot_release {
    uint64_t sbase;
    uint64_t sseed;
};

struct shm_seed_register {
    uint64_t sbase;
    uint64_t sseed;
    pid_t pid;
};

struct shm_subslot_req {
    uint64_t sbase;
    uint64_t sseed;
    uint32_t idx;
    uint64_t addr;
};

static int fd = -1;

/* Utility: Bind to a specific core to reduce noise */
void pin_to_core(int core_id) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(core_id, &cpuset);
    sched_setaffinity(0, sizeof(cpu_set_t), &cpuset);
}

/* Utility: Get current time in seconds */
double get_time_sec() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

/* Test 1: Allocation Latency (Kernel vs User overhead) */
void test_allocation_latency() {
    struct shm_slot_info info;
    struct shm_slot_release rel_req;
    uint64_t start, end;
    uint64_t total_cycles = 0;
    int iterations = 1000;
    int valid_samples = 0;
    
    printf("\n=== [Microbenchmark] Allocation/Free Latency ===\n");
    printf("Note: This measures full ioctl round-trip. Kernel-only time is smaller.\n");

    // Warmup
    for(int i=0; i<10; i++) {
        info.sbase = 0x1234; // Token
        info.sseed = 4096;   // Size
        ioctl(fd, SHM_IOC_REQUEST_SLOT, &info);
        
        rel_req.sbase = info.sbase;
        rel_req.sseed = info.sseed;
        ioctl(fd, SHM_IOC_RELEASE_SLOT, &rel_req);
    }

    for(int i=0; i<iterations; i++) {
        info.sbase = i + 0x10000; // Unique token
        info.sseed = 4096;
        
        start = __rdtsc();
        int ret = ioctl(fd, SHM_IOC_REQUEST_SLOT, &info);
        end = __rdtsc();
        
        if (ret == 0) {
            total_cycles += (end - start);
            valid_samples++;
            
            // Cleanup
            rel_req.sbase = info.sbase;
            rel_req.sseed = info.sseed;
            ioctl(fd, SHM_IOC_RELEASE_SLOT, &rel_req);
        }
    }

    if (valid_samples > 0) {
        printf("Average Allocation Latency (Syscall + Kernel): %lu cycles\n", total_cycles / valid_samples);
        printf("Target (Kernel Core): < 300 cycles\n");
        printf("Analysis: Syscall overhead is typically >1000 cycles. Check dmesg for internal kernel timing if implemented.\n");
    }
}

/* Test 2: Memory Access Overhead */
void test_memory_access_overhead() {
    printf("\n=== [Microbenchmark] Memory Access Overhead ===\n");
    
    size_t size = 100 * 1024 * 1024; // 100 MB
    volatile char *baseline_mem = (char *)malloc(size);
    volatile char *shm_mem = NULL;
    
    if (!baseline_mem) {
        perror("malloc failed");
        return;
    }
    
    // Setup SHM
    struct shm_slot_info info;
    info.sbase = 0x9999;
    info.sseed = size; // Trying to request large slot, may need multiple subslots or large subslot config
    // For this test, we might just use a standard subslot and access it repeatedly to measure access time
    // Resetting to standard subslot size request for reliability
    info.sseed = 2 * 1024 * 1024; // 2MB subslot
    
    if (ioctl(fd, SHM_IOC_REQUEST_SLOT, &info) < 0) {
        perror("SHM alloc failed");
        free((void*)baseline_mem);
        return;
    }

    // Register seed
    struct shm_seed_register seed_req;
    seed_req.sbase = info.sbase;
    seed_req.sseed = info.sseed;
    seed_req.pid = 0; // Current
    ioctl(fd, SHM_IOC_REGISTER_SEED, &seed_req);

    // Get address of first subslot
    struct shm_subslot_req addr_req;
    addr_req.sbase = info.sbase;
    addr_req.sseed = info.sseed;
    addr_req.idx = 0; // Assuming idx 0 is valid for this perf test (depends on randomization)
    
    // We need to find a VALID subslot for the test
    int found = 0;
    for(int i=0; i<info.num_sublots; i++) {
        addr_req.idx = i;
        if (ioctl(fd, SHM_IOC_GET_SUBSLOT_ADDR, &addr_req) == 0) {
            shm_mem = (char *)(uintptr_t)addr_req.addr;
            found = 1;
            break;
        }
    }
    
    if (!found || !shm_mem) {
        printf("Could not find a valid subslot for performance test.\n");
        goto cleanup;
    }

    printf("Testing on valid subslot at: %p\n", shm_mem);
    
    // Test parameters
    long long ops = 100000000; // 100M ops
    
    // 1. Baseline Write
    uint64_t start, end;
    start = __rdtsc();
    for(long long i=0; i<ops; i++) {
        baseline_mem[i % size] = (char)i;
    }
    end = __rdtsc();
    uint64_t base_cycles = end - start;
    
    // 2. SHM Write
    start = __rdtsc();
    for(long long i=0; i<ops; i++) {
        // Accessing within the 2MB subslot range to avoid segfault
        shm_mem[i % (2 * 1024 * 1024)] = (char)i;
    }
    end = __rdtsc();
    uint64_t shm_cycles = end - start;
    
    double overhead = ((double)shm_cycles - base_cycles) / base_cycles * 100.0;
    
    printf("Baseline (malloc) cycles: %lu\n", base_cycles);
    printf("SHM cycles:             %lu\n", shm_cycles);
    printf("Overhead:               %.2f%%\n", overhead);
    
    if (overhead <= 5.0) {
        printf("Result: PASS (<= 5%%)\n");
    } else {
        printf("Result: WARNING (> 5%%). Note: Ensure CPU frequency scaling is off.\n");
    }

cleanup:
    // Cleanup
    struct shm_slot_release rel_req;
    rel_req.sbase = info.sbase;
    rel_req.sseed = info.sseed;
    ioctl(fd, SHM_IOC_UNREGISTER_SEED, &seed_req);
    ioctl(fd, SHM_IOC_RELEASE_SLOT, &rel_req);
    free((void*)baseline_mem);
}

int main(int argc, char *argv[]) {
    fd = open("/dev/shm_isolation", O_RDWR);
    if (fd < 0) {
        perror("Failed to open device");
        return 1;
    }
    
    pin_to_core(0); // Pin to core 0 for consistency
    
    test_allocation_latency();
    test_memory_access_overhead();
    
    close(fd);
    return 0;
}

