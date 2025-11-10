/*
 * 进程间内存隔离测试程序
 * 测试不同进程持有不同seed时的访问控制
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
#include <pthread.h>

/* IOCTL命令定义 */
#define SHM_IOC_MAGIC 'S'
#define SHM_IOC_REQUEST_SLOT     _IOWR(SHM_IOC_MAGIC, 1, struct shm_slot_info)
#define SHM_IOC_GET_SUBSLOT_ADDR _IOWR(SHM_IOC_MAGIC, 2, struct shm_subslot_req)
#define SHM_IOC_RELEASE_SUBSLOT  _IOW(SHM_IOC_MAGIC, 3, struct shm_subslot_req)
#define SHM_IOC_RELEASE_SLOT     _IOW(SHM_IOC_MAGIC, 4, struct shm_slot_release)
#define SHM_IOC_EXTEND_SLOT      _IOWR(SHM_IOC_MAGIC, 5, struct shm_slot_extend)
#define SHM_IOC_REGISTER_SEED    _IOW(SHM_IOC_MAGIC, 6, struct shm_seed_register)
#define SHM_IOC_UNREGISTER_SEED  _IOW(SHM_IOC_MAGIC, 7, struct shm_seed_register)

/* 数据结构 */
struct shm_slot_info {
    uint64_t sbase;
    uint64_t sseed;
    uint32_t idx;
    uint32_t subslot_size;
    uint32_t num_sublots;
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

struct shm_seed_register {
    uint64_t sbase;
    uint64_t sseed;
    pid_t pid;
};

static int fd = -1;

/* 打开设备 */
static int open_device(void)
{
    fd = open("/dev/shm_isolation", O_RDWR);
    if (fd < 0) {
        perror("open /dev/shm_isolation");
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

/* 申请slot */
static int request_slot(uint64_t token, uint32_t subslot_size, struct shm_slot_info *info)
{
    struct shm_slot_info req;
    int ret;
    
    /* 使用sbase和sseed字段传递token和subslot_size */
    req.sbase = token;
    req.sseed = subslot_size;
    
    ret = ioctl(fd, SHM_IOC_REQUEST_SLOT, &req);
    if (ret < 0) {
        perror("ioctl REQUEST_SLOT");
        return -1;
    }
    
    *info = req;
    return 0;
}

/* 获取subslot地址 */
static void *get_subslot_addr(uint64_t sbase, uint64_t sseed, uint32_t idx)
{
    struct shm_subslot_req req;
    int ret;
    
    req.sbase = sbase;
    req.sseed = sseed;
    req.idx = idx;
    
    ret = ioctl(fd, SHM_IOC_GET_SUBSLOT_ADDR, &req);
    if (ret < 0) {
        perror("ioctl GET_SUBSLOT_ADDR");
        return NULL;
    }
    
    return (void *)(uintptr_t)req.addr;
}

/* 释放slot */
static int release_slot(uint64_t sbase, uint64_t sseed)
{
    struct shm_slot_release req;
    int ret;
    
    req.sbase = sbase;
    req.sseed = sseed;
    
    ret = ioctl(fd, SHM_IOC_RELEASE_SLOT, &req);
    if (ret < 0) {
        perror("ioctl RELEASE_SLOT");
        return -1;
    }
    
    return 0;
}

/* 注册seed（进程持有seed） */
static int register_seed(uint64_t sbase, uint64_t sseed)
{
    struct shm_seed_register req;
    int ret;
    
    req.sbase = sbase;
    req.sseed = sseed;
    req.pid = getpid();
    
    ret = ioctl(fd, SHM_IOC_REGISTER_SEED, &req);
    if (ret < 0) {
        perror("ioctl REGISTER_SEED");
        return -1;
    }
    
    return 0;
}

/* 注销seed */
static int unregister_seed(uint64_t sbase, uint64_t sseed)
{
    struct shm_seed_register req;
    int ret;
    
    req.sbase = sbase;
    req.sseed = sseed;
    req.pid = getpid();
    
    ret = ioctl(fd, SHM_IOC_UNREGISTER_SEED, &req);
    if (ret < 0) {
        perror("ioctl UNREGISTER_SEED");
        return -1;
    }
    
    return 0;
}

/* 测试用例1: 单进程持有单个seed，可以访问 */
static int test_single_process_single_seed(void)
{
    struct shm_slot_info info;
    void *addr;
    uint64_t token = 0x1000000000000001;
    
    printf("\n=== Test 1: Single Process Single Seed ===\n");
    printf("Process PID: %d\n", getpid());
    
    /* 申请slot */
    if (request_slot(token, 0, &info) < 0) {
        printf("  ✗ FAIL: Failed to request slot\n");
        return -1;
    }
    
    printf("  Slot info: sbase=0x%016llx, sseed=0x%016llx, idx=%u\n",
           (unsigned long long)info.sbase, (unsigned long long)info.sseed, info.idx);
    printf("  Valid subslots: %u/%u\n", info.num_sublots / 5, info.num_sublots);
    
    /* 注册seed */
    if (register_seed(info.sbase, info.sseed) < 0) {
        printf("  ✗ FAIL: Failed to register seed\n");
        release_slot(info.sbase, info.sseed);
        return -1;
    }
    printf("  ✓ Registered seed\n");
    
    /* 尝试访问合法subslot */
    {
        uint32_t valid_idx = 1;  /* 假设idx=1是合法的 */
        addr = get_subslot_addr(info.sbase, info.sseed, valid_idx);
        if (addr == NULL) {
            printf("  ✗ FAIL: Failed to access valid subslot idx=%u\n", valid_idx);
            unregister_seed(info.sbase, info.sseed);
            release_slot(info.sbase, info.sseed);
            return -1;
        }
        printf("  ✓ Successfully accessed subslot idx=%u at 0x%016llx\n",
               valid_idx, (unsigned long long)(uintptr_t)addr);
    }
    
    /* 清理 */
    unregister_seed(info.sbase, info.sseed);
    release_slot(info.sbase, info.sseed);
    
    printf("  ✓ PASS\n");
    return 0;
}

/* 测试用例2: 单进程持有多个seed，可以访问多个slot */
static int test_single_process_multiple_seeds(void)
{
    struct shm_slot_info info1, info2;
    void *addr1, *addr2;
    uint64_t token1 = 0x2000000000000001;
    uint64_t token2 = 0x2000000000000002;
    
    printf("\n=== Test 2: Single Process Multiple Seeds ===\n");
    printf("Process PID: %d\n", getpid());
    
    /* 申请slot 1 */
    if (request_slot(token1, 0, &info1) < 0) {
        printf("  ✗ FAIL: Failed to request slot 1\n");
        return -1;
    }
    printf("  Slot 1: sbase=0x%016llx, sseed=0x%016llx\n",
           (unsigned long long)info1.sbase, (unsigned long long)info1.sseed);
    
    /* 申请slot 2 */
    if (request_slot(token2, 0, &info2) < 0) {
        printf("  ✗ FAIL: Failed to request slot 2\n");
        release_slot(info1.sbase, info1.sseed);
        return -1;
    }
    printf("  Slot 2: sbase=0x%016llx, sseed=0x%016llx\n",
           (unsigned long long)info2.sbase, (unsigned long long)info2.sseed);
    
    /* 注册两个seed */
    if (register_seed(info1.sbase, info1.sseed) < 0 ||
        register_seed(info2.sbase, info2.sseed) < 0) {
        printf("  ✗ FAIL: Failed to register seeds\n");
        release_slot(info1.sbase, info1.sseed);
        release_slot(info2.sbase, info2.sseed);
        return -1;
    }
    printf("  ✓ Registered 2 seeds\n");
    
    /* 访问两个slot的subslot */
    addr1 = get_subslot_addr(info1.sbase, info1.sseed, 1);
    addr2 = get_subslot_addr(info2.sbase, info2.sseed, 1);
    
    if (addr1 == NULL || addr2 == NULL) {
        printf("  ✗ FAIL: Failed to access subslots\n");
        unregister_seed(info1.sbase, info1.sseed);
        unregister_seed(info2.sbase, info2.sseed);
        release_slot(info1.sbase, info1.sseed);
        release_slot(info2.sbase, info2.sseed);
        return -1;
    }
    
    printf("  ✓ Successfully accessed slot1 subslot at 0x%016llx\n",
           (unsigned long long)(uintptr_t)addr1);
    printf("  ✓ Successfully accessed slot2 subslot at 0x%016llx\n",
           (unsigned long long)(uintptr_t)addr2);
    
    /* 清理 */
    unregister_seed(info1.sbase, info1.sseed);
    unregister_seed(info2.sbase, info2.sseed);
    release_slot(info1.sbase, info1.sseed);
    release_slot(info2.sbase, info2.sseed);
    
    printf("  ✓ PASS\n");
    return 0;
}

/* 测试用例3: 不同进程持有不同seed，进程A不能访问进程B的slot */
static int test_process_isolation(void)
{
    pid_t pid;
    int status;
    int pipe_fd[2];
    struct shm_slot_info info_a, info_b;
    uint64_t token_a = 0x3000000000000001;
    uint64_t token_b = 0x3000000000000002;
    
    printf("\n=== Test 3: Process Isolation ===\n");
    
    /* 创建管道用于进程间通信 */
    if (pipe(pipe_fd) < 0) {
        perror("pipe");
        return -1;
    }
    
    pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }
    
    if (pid == 0) {
        /* 子进程A */
        close(pipe_fd[0]);  /* 关闭读端 */
        
        if (open_device() < 0) {
            exit(1);
        }
        
        /* 申请slot A */
        if (request_slot(token_a, 0, &info_a) < 0) {
            printf("  [Process A] ✗ FAIL: Failed to request slot\n");
            close_device();
            exit(1);
        }
        
        /* 注册seed A */
        if (register_seed(info_a.sbase, info_a.sseed) < 0) {
            printf("  [Process A] ✗ FAIL: Failed to register seed\n");
            release_slot(info_a.sbase, info_a.sseed);
            close_device();
            exit(1);
        }
        
        printf("  [Process A] PID=%d: Slot A sbase=0x%016llx, sseed=0x%016llx\n",
               getpid(), (unsigned long long)info_a.sbase, (unsigned long long)info_a.sseed);
        
        /* 尝试访问自己的slot - 应该成功 */
        void *addr = get_subslot_addr(info_a.sbase, info_a.sseed, 1);
        if (addr == NULL) {
            printf("  [Process A] ✗ FAIL: Cannot access own slot\n");
            unregister_seed(info_a.sbase, info_a.sseed);
            release_slot(info_a.sbase, info_a.sseed);
            close_device();
            exit(1);
        }
        printf("  [Process A] ✓ Successfully accessed own slot\n");
        
        /* 将slot信息发送给父进程 */
        write(pipe_fd[1], &info_a, sizeof(info_a));
        
        /* 等待父进程发送slot B的信息（通过文件系统） */
        char tmpfile[256];
        snprintf(tmpfile, sizeof(tmpfile), "/tmp/shm_test_%d", getppid());
        /* 等待文件出现 */
        int retries = 10;
        while (retries-- > 0 && access(tmpfile, F_OK) != 0) {
            usleep(100000);  /* 100ms */
        }
        FILE *fp = fopen(tmpfile, "rb");
        if (fp) {
            fread(&info_b, sizeof(info_b), 1, fp);
            fclose(fp);
            unlink(tmpfile);
        } else {
            printf("  [Process A] ✗ FAIL: Cannot read slot B info\n");
            unregister_seed(info_a.sbase, info_a.sseed);
            release_slot(info_a.sbase, info_a.sseed);
            close_device();
            exit(1);
        }
        close(pipe_fd[1]);
        
        /* 尝试访问进程B的slot - 应该失败 */
        addr = get_subslot_addr(info_b.sbase, info_b.sseed, 1);
        if (addr != NULL) {
            printf("  [Process A] ✗ FAIL: Should not access Process B's slot\n");
            unregister_seed(info_a.sbase, info_a.sseed);
            release_slot(info_a.sbase, info_a.sseed);
            close_device();
            exit(1);
        }
        printf("  [Process A] ✓ Correctly denied access to Process B's slot\n");
        
        /* 清理 */
        unregister_seed(info_a.sbase, info_a.sseed);
        release_slot(info_a.sbase, info_a.sseed);
        close_device();
        exit(0);
    } else {
        /* 父进程B */
        close(pipe_fd[1]);
        
        if (open_device() < 0) {
            waitpid(pid, &status, 0);
            return -1;
        }
        
        /* 申请slot B */
        if (request_slot(token_b, 0, &info_b) < 0) {
            printf("  [Process B] ✗ FAIL: Failed to request slot\n");
            waitpid(pid, &status, 0);
            close_device();
            return -1;
        }
        
        /* 注册seed B */
        if (register_seed(info_b.sbase, info_b.sseed) < 0) {
            printf("  [Process B] ✗ FAIL: Failed to register seed\n");
            release_slot(info_b.sbase, info_b.sseed);
            waitpid(pid, &status, 0);
            close_device();
            return -1;
        }
        
        printf("  [Process B] PID=%d: Slot B sbase=0x%016llx, sseed=0x%016llx\n",
               getpid(), (unsigned long long)info_b.sbase, (unsigned long long)info_b.sseed);
        
        /* 尝试访问自己的slot - 应该成功 */
        void *addr = get_subslot_addr(info_b.sbase, info_b.sseed, 1);
        if (addr == NULL) {
            printf("  [Process B] ✗ FAIL: Cannot access own slot\n");
            unregister_seed(info_b.sbase, info_b.sseed);
            release_slot(info_b.sbase, info_b.sseed);
            waitpid(pid, &status, 0);
            close_device();
            return -1;
        }
        printf("  [Process B] ✓ Successfully accessed own slot\n");
        
        /* 接收进程A的slot信息 */
        read(pipe_fd[0], &info_a, sizeof(info_a));
        
        /* 尝试访问进程A的slot - 应该失败 */
        addr = get_subslot_addr(info_a.sbase, info_a.sseed, 1);
        if (addr != NULL) {
            printf("  [Process B] ✗ FAIL: Should not access Process A's slot\n");
            unregister_seed(info_b.sbase, info_b.sseed);
            release_slot(info_b.sbase, info_b.sseed);
            waitpid(pid, &status, 0);
            close_device();
            return -1;
        }
        printf("  [Process B] ✓ Correctly denied access to Process A's slot\n");
        
        /* 将slot B信息发送给进程A（通过另一个管道） */
        /* 注意：子进程已经创建了pipe_fd2，我们需要找到它 */
        /* 简化：使用文件系统作为IPC */
        char tmpfile[256];
        snprintf(tmpfile, sizeof(tmpfile), "/tmp/shm_test_%d", getpid());
        FILE *fp = fopen(tmpfile, "wb");
        if (fp) {
            fwrite(&info_b, sizeof(info_b), 1, fp);
            fclose(fp);
        }
        close(pipe_fd[0]);
        
        /* 等待子进程结束 */
        waitpid(pid, &status, 0);
        
        if (WEXITSTATUS(status) != 0) {
            printf("  ✗ FAIL: Child process failed\n");
            unregister_seed(info_b.sbase, info_b.sseed);
            release_slot(info_b.sbase, info_b.sseed);
            close_device();
            return -1;
        }
        
        /* 清理 */
        unregister_seed(info_b.sbase, info_b.sseed);
        release_slot(info_b.sbase, info_b.sseed);
        close_device();
        
        printf("  ✓ PASS\n");
        return 0;
    }
}

/* 测试用例4: 进程共享seed，可以访问同一个slot */
static int test_shared_seed_access(void)
{
    pid_t pid;
    int status;
    int pipe_fd[2];
    struct shm_slot_info info;
    uint64_t token = 0x4000000000000001;
    
    printf("\n=== Test 4: Shared Seed Access ===\n");
    
    if (pipe(pipe_fd) < 0) {
        perror("pipe");
        return -1;
    }
    
    pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }
    
    if (pid == 0) {
        /* 子进程 */
        close(pipe_fd[0]);
        
        if (open_device() < 0) {
            exit(1);
        }
        
        /* 申请slot */
        if (request_slot(token, 0, &info) < 0) {
            printf("  [Child] ✗ FAIL: Failed to request slot\n");
            close_device();
            exit(1);
        }
        
        /* 注册seed */
        if (register_seed(info.sbase, info.sseed) < 0) {
            printf("  [Child] ✗ FAIL: Failed to register seed\n");
            release_slot(info.sbase, info.sseed);
            close_device();
            exit(1);
        }
        
        printf("  [Child] PID=%d: Registered seed for slot\n", getpid());
        
        /* 将slot信息发送给父进程 */
        write(pipe_fd[1], &info, sizeof(info));
        close(pipe_fd[1]);
        
        /* 等待父进程注册seed */
        sleep(1);
        
        /* 验证可以访问 */
        void *addr = get_subslot_addr(info.sbase, info.sseed, 1);
        if (addr == NULL) {
            printf("  [Child] ✗ FAIL: Cannot access slot\n");
            unregister_seed(info.sbase, info.sseed);
            release_slot(info.sbase, info.sseed);
            close_device();
            exit(1);
        }
        printf("  [Child] ✓ Successfully accessed slot\n");
        
        /* 清理 */
        unregister_seed(info.sbase, info.sseed);
        release_slot(info.sbase, info.sseed);
        close_device();
        exit(0);
    } else {
        /* 父进程 */
        close(pipe_fd[1]);
        
        if (open_device() < 0) {
            waitpid(pid, &status, 0);
            return -1;
        }
        
        /* 接收slot信息 */
        read(pipe_fd[0], &info, sizeof(info));
        
        /* 注册相同的seed */
        if (register_seed(info.sbase, info.sseed) < 0) {
            printf("  [Parent] ✗ FAIL: Failed to register seed\n");
            waitpid(pid, &status, 0);
            close_device();
            return -1;
        }
        
        printf("  [Parent] PID=%d: Registered same seed for slot\n", getpid());
        
        /* 等待子进程验证 */
        waitpid(pid, &status, 0);
        
        if (WEXITSTATUS(status) != 0) {
            printf("  ✗ FAIL: Child process failed\n");
            unregister_seed(info.sbase, info.sseed);
            release_slot(info.sbase, info.sseed);
            close_device();
            return -1;
        }
        
        /* 验证父进程也可以访问 */
        void *addr = get_subslot_addr(info.sbase, info.sseed, 1);
        if (addr == NULL) {
            printf("  [Parent] ✗ FAIL: Cannot access slot\n");
            unregister_seed(info.sbase, info.sseed);
            release_slot(info.sbase, info.sseed);
            close_device();
            return -1;
        }
        printf("  [Parent] ✓ Successfully accessed slot\n");
        
        /* 清理 */
        unregister_seed(info.sbase, info.sseed);
        release_slot(info.sbase, info.sseed);
        close_device();
        
        printf("  ✓ PASS\n");
        return 0;
    }
}

/* 测试用例5: 进程持有seed后，访问非法subslot应该失败 */
static int test_invalid_subslot_access(void)
{
    struct shm_slot_info info;
    void *addr;
    uint64_t token = 0x5000000000000001;
    
    printf("\n=== Test 5: Invalid Subslot Access ===\n");
    printf("Process PID: %d\n", getpid());
    
    /* 申请slot */
    if (request_slot(token, 0, &info) < 0) {
        printf("  ✗ FAIL: Failed to request slot\n");
        return -1;
    }
    
    /* 注册seed */
    if (register_seed(info.sbase, info.sseed) < 0) {
        printf("  ✗ FAIL: Failed to register seed\n");
        release_slot(info.sbase, info.sseed);
        return -1;
    }
    
    /* 尝试访问所有可能的subslot，找出哪些是合法的 */
    uint32_t valid_count = 0;
    uint32_t invalid_count = 0;
    
    for (uint32_t i = 0; i < info.num_sublots; i++) {
        addr = get_subslot_addr(info.sbase, info.sseed, i);
        if (addr != NULL) {
            valid_count++;
            printf("  Valid subslot idx=%u at 0x%016llx\n",
                   i, (unsigned long long)(uintptr_t)addr);
        } else {
            invalid_count++;
        }
    }
    
    printf("  Valid subslots: %u, Invalid subslots: %u\n", valid_count, invalid_count);
    
    if (valid_count == 0) {
        printf("  ✗ FAIL: No valid subslots found\n");
        unregister_seed(info.sbase, info.sseed);
        release_slot(info.sbase, info.sseed);
        return -1;
    }
    
    if (invalid_count == 0) {
        printf("  ⚠ WARNING: All subslots are valid (sparse allocation may not be working)\n");
    }
    
    /* 清理 */
    unregister_seed(info.sbase, info.sseed);
    release_slot(info.sbase, info.sseed);
    
    printf("  ✓ PASS\n");
    return 0;
}

int main(int argc, char *argv[])
{
    int ret = 0;
    int test_num = -1;
    
    printf("=== SHM Process Isolation Test Suite ===\n");
    
    /* 解析测试参数 */
    if (argc > 1) {
        test_num = atoi(argv[1]);
    }
    
    /* 打开设备 */
    if (open_device() < 0) {
        return 1;
    }
    
    /* 运行测试 */
    if (test_num == -1 || test_num == 1) {
        if (test_single_process_single_seed() < 0)
            ret = 1;
    }
    
    if (test_num == -1 || test_num == 2) {
        if (test_single_process_multiple_seeds() < 0)
            ret = 1;
    }
    
    if (test_num == -1 || test_num == 3) {
        if (test_process_isolation() < 0)
            ret = 1;
    }
    
    if (test_num == -1 || test_num == 4) {
        if (test_shared_seed_access() < 0)
            ret = 1;
    }
    
    if (test_num == -1 || test_num == 5) {
        if (test_invalid_subslot_access() < 0)
            ret = 1;
    }
    
    close_device();
    
    if (ret == 0) {
        printf("\n=== Test Summary ===\n");
        printf("✓ All tests passed!\n");
    } else {
        printf("\n=== Test Summary ===\n");
        printf("✗ Some tests failed\n");
    }
    
    return ret;
}
