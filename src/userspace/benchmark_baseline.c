/*
 * Baseline性能测试程序
 * 测试POSIX shm、System V shm、匿名mmap等baseline的性能
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>
#include <errno.h>

/* RDTSC指令读取CPU时间戳 */
static inline uint64_t rdtsc(void)
{
    uint32_t lo, hi;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

#define TEST_ITERATIONS 10000
#define TEST_SIZES_COUNT 5
static size_t test_sizes[TEST_SIZES_COUNT] = {
    4 * 1024,      /* 4KB */
    64 * 1024,     /* 64KB */
    256 * 1024,    /* 256KB */
    1 * 1024 * 1024,  /* 1MB */
    4 * 1024 * 1024,  /* 4MB */
};

/* 测试结果结构 */
struct benchmark_result {
    uint64_t alloc_cycles;
    uint64_t free_cycles;
    uint64_t access_cycles;
    double alloc_time_us;
    double free_time_us;
    double access_time_us;
};

/**
 * 测试POSIX共享内存性能
 */
static void benchmark_posix_shm(size_t size, int iterations, 
                                struct benchmark_result *result)
{
    char shm_name[64];
    int fd;
    void *addr;
    uint64_t total_alloc = 0, total_free = 0, total_access = 0;
    int i;
    
    snprintf(shm_name, sizeof(shm_name), "/shm_test_%d", getpid());
    
    printf("  Testing POSIX shm (size=%zu)...\n", size);
    
    /* 预热 */
    for (i = 0; i < 10; i++) {
        fd = shm_open(shm_name, O_CREAT | O_RDWR | O_TRUNC, 0666);
        if (fd >= 0) {
            ftruncate(fd, size);
            addr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            if (addr != MAP_FAILED) {
                munmap(addr, size);
            }
            close(fd);
            shm_unlink(shm_name);
        }
    }
    
    /* 测试分配 */
    for (i = 0; i < iterations; i++) {
        uint64_t start, end;
        
        start = rdtsc();
        fd = shm_open(shm_name, O_CREAT | O_RDWR | O_TRUNC, 0666);
        if (fd < 0) continue;
        ftruncate(fd, size);
        addr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        end = rdtsc();
        
        if (addr != MAP_FAILED) {
            total_alloc += (end - start);
            
            /* 测试访问 */
            start = rdtsc();
            volatile char *vptr = (volatile char *)addr;
            char value = *vptr;
            (void)value;
            end = rdtsc();
            total_access += (end - start);
            
            /* 测试释放 */
            start = rdtsc();
            munmap(addr, size);
            close(fd);
            shm_unlink(shm_name);
            end = rdtsc();
            total_free += (end - start);
        }
    }
    
    result->alloc_cycles = total_alloc / iterations;
    result->free_cycles = total_free / iterations;
    result->access_cycles = total_access / iterations;
    
    /* 转换为微秒（假设2.5GHz CPU） */
    result->alloc_time_us = result->alloc_cycles / 2500.0;
    result->free_time_us = result->free_cycles / 2500.0;
    result->access_time_us = result->access_cycles / 2500.0;
}

/**
 * 测试System V共享内存性能
 */
static void benchmark_sysv_shm(size_t size, int iterations,
                               struct benchmark_result *result)
{
    key_t key;
    int shmid;
    void *addr;
    uint64_t total_alloc = 0, total_free = 0, total_access = 0;
    int i;
    
    printf("  Testing System V shm (size=%zu)...\n", size);
    
    /* 预热 */
    for (i = 0; i < 10; i++) {
        key = ftok("/tmp", 'R' + i);
        shmid = shmget(key, size, IPC_CREAT | 0666);
        if (shmid >= 0) {
            addr = shmat(shmid, NULL, 0);
            if (addr != (void *)-1) {
                shmdt(addr);
            }
            shmctl(shmid, IPC_RMID, NULL);
        }
    }
    
    /* 测试 */
    for (i = 0; i < iterations; i++) {
        uint64_t start, end;
        
        key = ftok("/tmp", 'R' + i);
        
        start = rdtsc();
        shmid = shmget(key, size, IPC_CREAT | 0666);
        if (shmid < 0) continue;
        addr = shmat(shmid, NULL, 0);
        end = rdtsc();
        
        if (addr != (void *)-1) {
            total_alloc += (end - start);
            
            /* 测试访问 */
            start = rdtsc();
            volatile char *vptr = (volatile char *)addr;
            char value = *vptr;
            (void)value;
            end = rdtsc();
            total_access += (end - start);
            
            /* 测试释放 */
            start = rdtsc();
            shmdt(addr);
            shmctl(shmid, IPC_RMID, NULL);
            end = rdtsc();
            total_free += (end - start);
        }
    }
    
    result->alloc_cycles = total_alloc / iterations;
    result->free_cycles = total_free / iterations;
    result->access_cycles = total_access / iterations;
    
    result->alloc_time_us = result->alloc_cycles / 2500.0;
    result->free_time_us = result->free_cycles / 2500.0;
    result->access_time_us = result->access_cycles / 2500.0;
}

/**
 * 测试匿名mmap性能（访问延迟基准）
 */
static void benchmark_anon_mmap(size_t size, int iterations,
                                struct benchmark_result *result)
{
    void *addr;
    uint64_t total_alloc = 0, total_free = 0, total_access = 0;
    int i;
    
    printf("  Testing anonymous mmap (size=%zu)...\n", size);
    
    /* 预热 */
    for (i = 0; i < 10; i++) {
        addr = mmap(NULL, size, PROT_READ | PROT_WRITE, 
                   MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        if (addr != MAP_FAILED) {
            munmap(addr, size);
        }
    }
    
    /* 测试 */
    for (i = 0; i < iterations; i++) {
        uint64_t start, end;
        
        start = rdtsc();
        addr = mmap(NULL, size, PROT_READ | PROT_WRITE,
                   MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        end = rdtsc();
        
        if (addr != MAP_FAILED) {
            total_alloc += (end - start);
            
            /* 测试访问 */
            start = rdtsc();
            volatile char *vptr = (volatile char *)addr;
            char value = *vptr;
            (void)value;
            end = rdtsc();
            total_access += (end - start);
            
            /* 测试释放 */
            start = rdtsc();
            munmap(addr, size);
            end = rdtsc();
            total_free += (end - start);
        }
    }
    
    result->alloc_cycles = total_alloc / iterations;
    result->free_cycles = total_free / iterations;
    result->access_cycles = total_access / iterations;
    
    result->alloc_time_us = result->alloc_cycles / 2500.0;
    result->free_time_us = result->free_cycles / 2500.0;
    result->access_time_us = result->access_cycles / 2500.0;
}

/**
 * 测试malloc性能
 */
static void benchmark_malloc(size_t size, int iterations,
                            struct benchmark_result *result)
{
    void *addr;
    uint64_t total_alloc = 0, total_free = 0, total_access = 0;
    int i;
    
    printf("  Testing malloc (size=%zu)...\n", size);
    
    /* 预热 */
    for (i = 0; i < 10; i++) {
        addr = malloc(size);
        if (addr) {
            free(addr);
        }
    }
    
    /* 测试 */
    for (i = 0; i < iterations; i++) {
        uint64_t start, end;
        
        start = rdtsc();
        addr = malloc(size);
        end = rdtsc();
        
        if (addr) {
            total_alloc += (end - start);
            
            /* 测试访问 */
            start = rdtsc();
            volatile char *vptr = (volatile char *)addr;
            char value = *vptr;
            (void)value;
            end = rdtsc();
            total_access += (end - start);
            
            /* 测试释放 */
            start = rdtsc();
            free(addr);
            end = rdtsc();
            total_free += (end - start);
        }
    }
    
    result->alloc_cycles = total_alloc / iterations;
    result->free_cycles = total_free / iterations;
    result->access_cycles = total_access / iterations;
    
    result->alloc_time_us = result->alloc_cycles / 2500.0;
    result->free_time_us = result->free_cycles / 2500.0;
    result->access_time_us = result->access_cycles / 2500.0;
}

int main(int argc, char *argv[])
{
    int i;
    
    printf("=== Baseline Performance Benchmark ===\n\n");
    printf("This program benchmarks POSIX shm, System V shm, ");
    printf("anonymous mmap, and malloc\n");
    printf("to provide baseline for comparison.\n\n");
    
    printf("Test iterations: %d\n", TEST_ITERATIONS);
    printf("CPU frequency assumption: 2.5 GHz\n\n");
    
    for (i = 0; i < TEST_SIZES_COUNT; i++) {
        struct benchmark_result posix, sysv, anon, malloc_result;
        
        printf("\n=== Size: %zu bytes ===\n", test_sizes[i]);
        
        /* POSIX shm */
        benchmark_posix_shm(test_sizes[i], TEST_ITERATIONS, &posix);
        printf("  POSIX shm: alloc=%lu cycles (%.2f us), "
               "free=%lu cycles (%.2f us), "
               "access=%lu cycles (%.2f us)\n",
               posix.alloc_cycles, posix.alloc_time_us,
               posix.free_cycles, posix.free_time_us,
               posix.access_cycles, posix.access_time_us);
        
        /* System V shm */
        benchmark_sysv_shm(test_sizes[i], TEST_ITERATIONS, &sysv);
        printf("  System V shm: alloc=%lu cycles (%.2f us), "
               "free=%lu cycles (%.2f us), "
               "access=%lu cycles (%.2f us)\n",
               sysv.alloc_cycles, sysv.alloc_time_us,
               sysv.free_cycles, sysv.free_time_us,
               sysv.access_cycles, sysv.access_time_us);
        
        /* Anonymous mmap */
        benchmark_anon_mmap(test_sizes[i], TEST_ITERATIONS, &anon);
        printf("  Anonymous mmap: alloc=%lu cycles (%.2f us), "
               "free=%lu cycles (%.2f us), "
               "access=%lu cycles (%.2f us) [BASELINE]\n",
               anon.alloc_cycles, anon.alloc_time_us,
               anon.free_cycles, anon.free_time_us,
               anon.access_cycles, anon.access_time_us);
        
        /* malloc */
        benchmark_malloc(test_sizes[i], TEST_ITERATIONS, &malloc_result);
        printf("  malloc: alloc=%lu cycles (%.2f us), "
               "free=%lu cycles (%.2f us), "
               "access=%lu cycles (%.2f us)\n",
               malloc_result.alloc_cycles, malloc_result.alloc_time_us,
               malloc_result.free_cycles, malloc_result.free_time_us,
               malloc_result.access_cycles, malloc_result.access_time_us);
        
        /* 计算相对于匿名mmap的损耗 */
        printf("\n  Overhead vs anonymous mmap:\n");
        printf("    POSIX shm access overhead: %.2f%%\n",
               (posix.access_cycles - anon.access_cycles) * 100.0 / anon.access_cycles);
        printf("    System V shm access overhead: %.2f%%\n",
               (sysv.access_cycles - anon.access_cycles) * 100.0 / anon.access_cycles);
    }
    
    printf("\n=== Benchmark Complete ===\n");
    printf("\nNote: Anonymous mmap is used as the baseline for access latency.\n");
    printf("Your system should achieve < 5%% overhead compared to anonymous mmap.\n");
    
    return 0;
}

