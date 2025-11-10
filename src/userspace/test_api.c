/*
 * 共享内存API测试程序
 * 测试所有API接口功能
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <time.h>

/* IOCTL命令定义（与内核一致） */
#define SHM_IOC_MAGIC 'S'
#define SHM_IOC_REQUEST_SLOT     _IOWR(SHM_IOC_MAGIC, 1, struct shm_slot_info)
#define SHM_IOC_GET_SUBSLOT_ADDR _IOWR(SHM_IOC_MAGIC, 2, struct shm_subslot_req)
#define SHM_IOC_RELEASE_SUBSLOT  _IOW(SHM_IOC_MAGIC, 3, struct shm_subslot_req)
#define SHM_IOC_RELEASE_SLOT     _IOW(SHM_IOC_MAGIC, 4, struct shm_slot_release)
#define SHM_IOC_EXTEND_SLOT      _IOWR(SHM_IOC_MAGIC, 5, struct shm_slot_extend)

/* 数据结构（与内核一致） */
struct shm_slot_info {
    uint64_t sbase;
    uint64_t sseed;
    uint32_t idx;
    uint32_t subslot_size;
    uint32_t num_sublots;
};

struct shm_slot_request {
    uint64_t token;
    uint32_t subslot_size;
};

struct shm_subslot_req {
    uint64_t sbase;
    uint64_t sseed;
    uint32_t idx;
    uint64_t addr;
};

struct shm_slot_release {
    uint64_t sbase;
    uint64_t sseed;
};

struct shm_slot_extend {
    uint64_t sbase;
    uint64_t sseed;
    struct shm_slot_info new_info;
};

#define DEVICE_PATH "/dev/shm_isolation"

static int fd = -1;

/* 打开设备 */
static int open_device(void)
{
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        perror("open device");
        return -1;
    }
    return 0;
}

/* 关闭设备 */
static void close_device(void)
{
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
}

/* 测试1: Slot申请 */
static int test_request_slot(void)
{
    struct shm_slot_info info;
    uint64_t token = 0x1234567890ABCDEF;
    uint32_t subslot_size = 0;  /* 使用默认大小 */
    int ret;
    
    printf("\n=== Test 1: Request Slot ===\n");
    
    /* 准备输入数据：token和subslot_size */
    info.sbase = token;  /* 临时使用sbase字段传递token */
    info.sseed = subslot_size;  /* 临时使用sseed字段传递subslot_size */
    
    ret = ioctl(fd, SHM_IOC_REQUEST_SLOT, &info);
    if (ret < 0) {
        perror("ioctl REQUEST_SLOT");
        return -1;
    }
    
    printf("  Token: 0x%016llx\n", (unsigned long long)token);
    printf("  Subslot size: %u (0=default)\n", subslot_size);
    printf("  Result: sbase=0x%016llx, sseed=0x%016llx, idx=%u\n",
           (unsigned long long)info.sbase,
           (unsigned long long)info.sseed,
           info.idx);
    printf("  Subslot size: %u bytes, Num subslots: %u\n",
           info.subslot_size, info.num_sublots);
    
    if (info.sbase != 0 && info.sseed != 0) {
        printf("  ✓ PASS\n");
        return 0;
    } else {
        printf("  ✗ FAIL: Invalid slot info\n");
        return -1;
    }
}

/* 测试2: 获取Sub-slot地址 */
static int test_get_subslot_addr(uint64_t sbase, uint64_t sseed)
{
    struct shm_subslot_req req;
    int ret;
    
    printf("\n=== Test 2: Get Sub-slot Address ===\n");
    
    req.sbase = sbase;
    req.sseed = sseed;
    req.idx = 0;  /* 元数据块 */
    
    ret = ioctl(fd, SHM_IOC_GET_SUBSLOT_ADDR, &req);
    if (ret < 0) {
        perror("ioctl GET_SUBSLOT_ADDR (idx=0)");
        return -1;
    }
    
    printf("  Metadata block (idx=0): 0x%016llx\n",
           (unsigned long long)req.addr);
    
    req.idx = 1;  /* 第1个sub-slot */
    ret = ioctl(fd, SHM_IOC_GET_SUBSLOT_ADDR, &req);
    if (ret < 0) {
        perror("ioctl GET_SUBSLOT_ADDR (idx=1)");
        return -1;
    }
    
    printf("  Sub-slot 1 (idx=1): 0x%016llx\n",
           (unsigned long long)req.addr);
    
    if (req.addr != 0) {
        printf("  ✓ PASS\n");
        return 0;
    } else {
        printf("  ✗ FAIL: Invalid address\n");
        return -1;
    }
}

/* 测试3: 释放Sub-slot */
static int test_release_subslot(uint64_t sbase, uint64_t sseed)
{
    struct shm_subslot_req req;
    int ret;
    
    printf("\n=== Test 3: Release Sub-slot ===\n");
    
    req.sbase = sbase;
    req.sseed = sseed;
    req.idx = 1;  /* 释放第1个sub-slot */
    
    ret = ioctl(fd, SHM_IOC_RELEASE_SUBSLOT, &req);
    if (ret < 0) {
        perror("ioctl RELEASE_SUBSLOT");
        return -1;
    }
    
    printf("  Released sub-slot idx=%u\n", req.idx);
    printf("  ✓ PASS\n");
    
    return 0;
}

/* 测试4: Slot扩展 */
static int test_extend_slot(uint64_t sbase, uint64_t sseed)
{
    struct shm_slot_extend req;
    int ret;
    
    printf("\n=== Test 4: Extend Slot ===\n");
    
    req.sbase = sbase;
    req.sseed = sseed;
    
    ret = ioctl(fd, SHM_IOC_EXTEND_SLOT, &req);
    if (ret < 0) {
        perror("ioctl EXTEND_SLOT");
        return -1;
    }
    
    printf("  Original slot: sbase=0x%016llx, sseed=0x%016llx\n",
           (unsigned long long)sbase, (unsigned long long)sseed);
    printf("  Extended slot: sbase=0x%016llx, sseed=0x%016llx, idx=%u\n",
           (unsigned long long)req.new_info.sbase,
           (unsigned long long)req.new_info.sseed,
           req.new_info.idx);
    
    if (req.new_info.sbase != 0 && req.new_info.sseed != 0) {
        printf("  ✓ PASS\n");
        return 0;
    } else {
        printf("  ✗ FAIL: Invalid extended slot info\n");
        return -1;
    }
}

/* 测试5: Slot释放 */
static int test_release_slot(uint64_t sbase, uint64_t sseed)
{
    struct shm_slot_release req;
    int ret;
    
    printf("\n=== Test 5: Release Slot ===\n");
    
    req.sbase = sbase;
    req.sseed = sseed;
    
    ret = ioctl(fd, SHM_IOC_RELEASE_SLOT, &req);
    if (ret < 0) {
        perror("ioctl RELEASE_SLOT");
        return -1;
    }
    
    printf("  Released slot: sbase=0x%016llx, sseed=0x%016llx\n",
           (unsigned long long)sbase, (unsigned long long)sseed);
    printf("  ✓ PASS\n");
    
    return 0;
}

/* 测试6: 多个Slot申请 */
static int test_multiple_slots(void)
{
    struct shm_slot_info info;
    uint64_t token;
    uint32_t subslot_size = 0;
    int ret;
    int i;
    int success_count = 0;
    
    printf("\n=== Test 6: Multiple Slot Requests ===\n");
    
    for (i = 0; i < 5; i++) {
        token = 0x1000000000000000ULL + i;
        info.sbase = token;  /* 临时使用 */
        info.sseed = subslot_size;  /* 临时使用 */
        
        ret = ioctl(fd, SHM_IOC_REQUEST_SLOT, &info);
        if (ret == 0) {
            printf("  Slot %d: token=0x%016llx, idx=%u\n",
                   i, (unsigned long long)token, info.idx);
            success_count++;
        } else {
            printf("  Slot %d: FAILED (errno=%d)\n", i, errno);
        }
    }
    
    printf("  Successfully allocated %d/5 slots\n", success_count);
    
    if (success_count > 0) {
        printf("  ✓ PASS\n");
        return 0;
    } else {
        printf("  ✗ FAIL: No slots allocated\n");
        return -1;
    }
}

int main(int argc, char *argv[])
{
    struct shm_slot_info slot_info;
    int ret;
    int test_count = 0;
    int pass_count = 0;
    
    printf("=== SHM API Test Suite ===\n");
    
    /* 打开设备 */
    if (open_device() < 0) {
        fprintf(stderr, "Failed to open device: %s\n", DEVICE_PATH);
        fprintf(stderr, "Make sure the kernel module is loaded:\n");
        fprintf(stderr, "  sudo insmod kernel/shm_isolation.ko\n");
        return 1;
    }
    
    /* 测试1: Slot申请 */
    test_count++;
    ret = test_request_slot();
    if (ret == 0) {
        pass_count++;
    }
    
    /* 重新获取slot信息供后续测试使用 */
    {
        uint64_t token = 0x1234567890ABCDEF;
        uint32_t subslot_size = 0;
        slot_info.sbase = token;  /* 临时使用 */
        slot_info.sseed = subslot_size;  /* 临时使用 */
        if (ioctl(fd, SHM_IOC_REQUEST_SLOT, &slot_info) == 0) {
            /* slot_info现在包含返回的slot信息 */
        }
    }
    
    /* 测试2: 获取Sub-slot地址 */
    if (slot_info.sbase != 0) {
        test_count++;
        ret = test_get_subslot_addr(slot_info.sbase, slot_info.sseed);
        if (ret == 0) pass_count++;
    }
    
    /* 测试3: 释放Sub-slot */
    if (slot_info.sbase != 0) {
        test_count++;
        ret = test_release_subslot(slot_info.sbase, slot_info.sseed);
        if (ret == 0) pass_count++;
    }
    
    /* 测试4: Slot扩展 */
    if (slot_info.sbase != 0) {
        test_count++;
        ret = test_extend_slot(slot_info.sbase, slot_info.sseed);
        if (ret == 0) pass_count++;
    }
    
    /* 测试5: 多个Slot申请 */
    test_count++;
    ret = test_multiple_slots();
    if (ret == 0) pass_count++;
    
    /* 测试6: Slot释放 */
    if (slot_info.sbase != 0) {
        test_count++;
        ret = test_release_slot(slot_info.sbase, slot_info.sseed);
        if (ret == 0) pass_count++;
    }
    
    /* 关闭设备 */
    close_device();
    
    /* 总结 */
    printf("\n=== Test Summary ===\n");
    printf("Total tests: %d\n", test_count);
    printf("Passed: %d\n", pass_count);
    printf("Failed: %d\n", test_count - pass_count);
    
    if (pass_count == test_count) {
        printf("\n✓ All tests passed!\n");
        return 0;
    } else {
        printf("\n✗ Some tests failed\n");
        return 1;
    }
}

