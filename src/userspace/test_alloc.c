/*
 * 共享内存分配性能测试程序
 * 测量分配/释放操作的cycle数
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/time.h>

/* RDTSC指令读取CPU时间戳 */
static inline uint64_t rdtsc(void)
{
    uint32_t lo, hi;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

/* 测试参数 */
#define TEST_ITERATIONS    10000
#define TEST_SIZES_COUNT   10
static size_t test_sizes[TEST_SIZES_COUNT] = {
    4 * 1024,      /* 4KB */
    16 * 1024,     /* 16KB */
    64 * 1024,     /* 64KB */
    256 * 1024,    /* 256KB */
    1 * 1024 * 1024,  /* 1MB */
    4 * 1024 * 1024,  /* 4MB */
    16 * 1024 * 1024, /* 16MB */
    64 * 1024 * 1024, /* 64MB */
    256 * 1024 * 1024, /* 256MB */
    1024 * 1024 * 1024, /* 1GB */
};

/* TODO: 实现实际的分配函数（通过系统调用或设备文件） */
static void *shm_alloc_test(size_t size)
{
    /* 占位函数，实际需要调用内核模块提供的接口 */
    return malloc(size);
}

static void shm_free_test(void *ptr)
{
    /* 占位函数 */
    free(ptr);
}

/**
 * 测试分配性能
 */
void test_allocation_performance(size_t size, int iterations)
{
    uint64_t *cycles = malloc(sizeof(uint64_t) * iterations);
    uint64_t total_cycles = 0;
    uint64_t min_cycles = UINT64_MAX;
    uint64_t max_cycles = 0;
    int i;
    
    printf("Testing allocation size: %zu bytes, iterations: %d\n",
           size, iterations);
    
    /* 预热 */
    for (i = 0; i < 10; i++) {
        void *ptr = shm_alloc_test(size);
        if (ptr) shm_free_test(ptr);
    }
    
    /* 执行测试 */
    for (i = 0; i < iterations; i++) {
        uint64_t start, end, delta;
        
        start = rdtsc();
        void *ptr = shm_alloc_test(size);
        end = rdtsc();
        
        if (!ptr) {
            printf("Error: Allocation failed at iteration %d\n", i);
            continue;
        }
        
        delta = end - start;
        cycles[i] = delta;
        total_cycles += delta;
        
        if (delta < min_cycles) min_cycles = delta;
        if (delta > max_cycles) max_cycles = delta;
        
        /* 释放 */
        start = rdtsc();
        shm_free_test(ptr);
        end = rdtsc();
        total_cycles += (end - start);
        
        if (i % 1000 == 0) {
            printf("Progress: %d/%d\n", i, iterations);
        }
    }
    
    /* 计算统计信息 */
    uint64_t avg_cycles = total_cycles / (iterations * 2); /* 分配+释放 */
    
    printf("\n=== Results ===\n");
    printf("Size: %zu bytes\n", size);
    printf("Iterations: %d\n", iterations);
    printf("Min cycles: %lu\n", min_cycles);
    printf("Max cycles: %lu\n", max_cycles);
    printf("Avg cycles: %lu\n", avg_cycles);
    printf("Target: < 300 cycles\n");
    printf("Status: %s\n\n", avg_cycles < 300 ? "PASS" : "FAIL");
    
    free(cycles);
}

/**
 * 测试访问延迟
 */
void test_access_latency(size_t size, int iterations)
{
    void *ptr = shm_alloc_test(size);
    if (!ptr) {
        printf("Error: Failed to allocate memory for access test\n");
        return;
    }
    
    uint64_t total_latency = 0;
    volatile char *vptr = (volatile char *)ptr;
    int i;
    
    printf("Testing access latency, size: %zu bytes\n", size);
    
    for (i = 0; i < iterations; i++) {
        uint64_t start, end;
        
        start = rdtsc();
        char value = *vptr;  /* 读取操作 */
        (void)value;  /* 避免优化 */
        end = rdtsc();
        
        total_latency += (end - start);
    }
    
    uint64_t avg_latency = total_latency / iterations;
    uint64_t baseline_latency = 10; /* 假设基线延迟（需要实际测量） */
    double overhead = ((double)(avg_latency - baseline_latency) / baseline_latency) * 100;
    
    printf("\n=== Access Latency Results ===\n");
    printf("Avg latency: %lu cycles\n", avg_latency);
    printf("Overhead: %.2f%%\n", overhead);
    printf("Target: <= 5%%\n");
    printf("Status: %s\n\n", overhead <= 5.0 ? "PASS" : "FAIL");
    
    shm_free_test(ptr);
}

int main(int argc, char *argv[])
{
    int i;
    
    printf("=== SHM Allocation Performance Test ===\n\n");
    
    /* 测试不同大小的分配性能 */
    for (i = 0; i < TEST_SIZES_COUNT; i++) {
        test_allocation_performance(test_sizes[i], TEST_ITERATIONS);
    }
    
    /* 测试访问延迟 */
    printf("\n=== Access Latency Test ===\n");
    test_access_latency(4 * 1024, TEST_ITERATIONS);
    
    return 0;
}


