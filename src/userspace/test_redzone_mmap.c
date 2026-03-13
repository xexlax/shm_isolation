/*
 * RedZone 与 mmap 缺页测试
 * 1) 通过 mmap 映射 slot，写合法区间应成功
 * 2) 写 slot 末尾 RedZone 区间应触发 SIGSEGV
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <errno.h>
#include <signal.h>
#include <setjmp.h>

/* 与内核一致 */
#define SHM_REDZONE_SIZE  (2 * 1024)   /* 2KB */

/* IOCTL（与 test_api.c 一致） */
#define SHM_IOC_MAGIC 'S'
struct shm_slot_info {
	uint64_t sbase;
	uint64_t sseed;
	uint32_t idx;
	uint32_t subslot_size;
	uint32_t num_sublots;
};
#define SHM_IOC_REQUEST_SLOT  _IOWR(SHM_IOC_MAGIC, 1, struct shm_slot_info)
#define SHM_IOC_REGISTER_SEED _IOW(SHM_IOC_MAGIC, 6, struct shm_seed_register)
struct shm_seed_register {
	uint64_t sbase;
	uint64_t sseed;
	pid_t pid;
};

#define DEVICE_PATH "/dev/shm_isolation"

static sigjmp_buf segv_jmp;
static volatile int segv_received;

static void segv_handler(int sig)
{
	(void)sig;
	segv_received = 1;
	siglongjmp(segv_jmp, 1);
}

int main(void)
{
	int fd;
	struct shm_slot_info info;
	struct shm_seed_register reg;
	uint64_t token = 0x1234;
	uint32_t subslot_size = 2 * 1024 * 1024; /* 2MB */
	unsigned long slot_size;
	void *base;
	struct sigaction sa, old_sa;

	printf("=== RedZone / mmap fault test ===\n");

	fd = open(DEVICE_PATH, O_RDWR);
	if (fd < 0) {
		perror("open " DEVICE_PATH);
		return 1;
	}

	memset(&info, 0, sizeof(info));
	info.sbase = token;      /* 传入 token */
	info.sseed = subslot_size; /* 传入 subslot_size（低 4 字节） */
	if (ioctl(fd, SHM_IOC_REQUEST_SLOT, &info) != 0) {
		perror("REQUEST_SLOT");
		close(fd);
		return 1;
	}
	printf("Slot: idx=%u subslot_size=%u num_sublots=%u\n",
	       (unsigned)info.idx, (unsigned)info.subslot_size, (unsigned)info.num_sublots);

	reg.sbase = info.sbase;
	reg.sseed = info.sseed;
	reg.pid = getpid();
	if (ioctl(fd, SHM_IOC_REGISTER_SEED, &reg) != 0) {
		perror("REGISTER_SEED");
		close(fd);
		return 1;
	}

	slot_size = (unsigned long)info.subslot_size * (unsigned long)info.num_sublots;
	if (slot_size == 0) {
		printf("Invalid slot size\n");
		close(fd);
		return 1;
	}
	printf("Slot size: %lu bytes, RedZone: %u bytes\n", slot_size, SHM_REDZONE_SIZE);

	base = mmap(NULL, slot_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
	            (off_t)info.idx * (off_t)slot_size);
	if (base == MAP_FAILED) {
		perror("mmap");
		close(fd);
		return 1;
	}
	printf("mmap ok: %p\n", base);

	/* Test 1: 写合法区开头 */
	*(volatile char *)base = 0xab;
	printf("PASS: write at base\n");

	/* Test 2: 写合法区末尾（RedZone 前一页内） */
	if (slot_size > SHM_REDZONE_SIZE + 4096) {
		*(volatile char *)((char *)base + slot_size - SHM_REDZONE_SIZE - 4096) = 0xcd;
		printf("PASS: write at last valid page\n");
	}

	/* Test 3: 访问 RedZone 应触发 SIGSEGV */
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = segv_handler;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;
	if (sigaction(SIGSEGV, &sa, &old_sa) != 0) {
		perror("sigaction");
		munmap(base, slot_size);
		close(fd);
		return 1;
	}
	segv_received = 0;
	if (sigsetjmp(segv_jmp, 1) == 0) {
		/* 触碰 RedZone：slot 末尾 2KB 内 */
		volatile char *redzone = (char *)base + slot_size - 64;
		(void)*redzone;
		printf("FAIL: RedZone read did not raise SIGSEGV\n");
		sigaction(SIGSEGV, &old_sa, NULL);
		munmap(base, slot_size);
		close(fd);
		return 1;
	}
	sigaction(SIGSEGV, &old_sa, NULL);
	if (segv_received) {
		printf("PASS: RedZone access correctly raised SIGSEGV\n");
	} else {
		printf("FAIL: expected SIGSEGV\n");
		munmap(base, slot_size);
		close(fd);
		return 1;
	}

	munmap(base, slot_size);
	close(fd);
	printf("=== All RedZone tests passed ===\n");
	return 0;
}
