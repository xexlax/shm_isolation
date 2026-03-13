/*
 * 缺页处理与 RedZone 检测
 * 为 mmap 的 slot 提供 .fault：合法区间插入物理页，RedZone 区间返回 SIGSEGV
 */

#include "shm_core.h"
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/sched.h>

extern struct shm_pool *g_shm_pool;
extern u64 shm_check_access(u64 sbase, u64 sseed, pid_t pid);

/* 每个 slot 在 SVMA 中的逻辑大小（与 shm_mapping 中一致） */
#define SHM_SLOT_SIZE_BYTES  (SHM_DEFAULT_SLOT_SUBSLOTS * SHM_DEFAULT_SUBSLOT_SIZE)

static vm_fault_t shm_fault(struct vm_fault *vmf)
{
	struct vm_area_struct *vma = vmf->vma;
	struct shm_mmap_ctx *ctx = (struct shm_mmap_ctx *)vma->vm_private_data;
	struct shm_slot *slot;
	unsigned long offset_in_slot;  /* 在 slot 内的字节偏移 */
	void *kva;
	struct page *page;

	if (!ctx || !g_shm_pool)
		return VM_FAULT_SIGSEGV;

	if (ctx->slot_id >= SHM_SVMA_NUM_SLOTS)
		return VM_FAULT_SIGSEGV;

	slot = &g_shm_pool->slots[ctx->slot_id];
	if (atomic_read(&slot->refcount) == 0 || slot->base_addr == 0)
		return VM_FAULT_SIGSEGV;

	/*  fault 地址在 VMA 内的偏移（即 slot 内偏移，按单 slot 映射） */
	offset_in_slot = vmf->address - vma->vm_start;

	/* RedZone：slot 末尾 SHM_REDZONE_SIZE 字节不可访问 */
	if (offset_in_slot >= SHM_SLOT_SIZE_BYTES)
		return VM_FAULT_SIGSEGV;
	if (offset_in_slot >= SHM_SLOT_SIZE_BYTES - SHM_REDZONE_SIZE) {
		pr_warn("SHM: RedZone access denied: slot=%u offset=%lu\n",
			ctx->slot_id, offset_in_slot);
		return VM_FAULT_SIGSEGV;
	}

	kva = (void *)(uintptr_t)(slot->base_addr + offset_in_slot);
	page = vmalloc_to_page(kva);
	if (!page)
		return VM_FAULT_SIGSEGV;

	if (vm_insert_page(vma, vmf->address, page) != 0)
		return VM_FAULT_SIGBUS;
	return VM_FAULT_NOPAGE;
}

static void shm_vm_close(struct vm_area_struct *vma)
{
	struct shm_mmap_ctx *ctx = (struct shm_mmap_ctx *)vma->vm_private_data;
	if (ctx)
		kfree(ctx);
}

static const struct vm_operations_struct shm_vm_ops = {
	.fault = shm_fault,
	.close = shm_vm_close,
};

/**
 * 供设备 mmap 使用：根据 (slot_id) 填充 ctx，并返回该 slot 的字节大小（含 RedZone 前的可用区由 fault 内用 SHM_SLOT_SIZE_BYTES 界定）
 */
int shm_mmap_slot_ctx(struct shm_mmap_ctx *ctx, u32 slot_id)
{
	struct shm_slot *slot;

	if (!g_shm_pool || !ctx)
		return -ENODEV;
	if (slot_id >= SHM_SVMA_NUM_SLOTS)
		return -EINVAL;

	slot = &g_shm_pool->slots[slot_id];
	if (atomic_read(&slot->refcount) == 0 || slot->base_addr == 0)
		return -EINVAL;

	if (shm_check_access(slot->base_addr, slot->seed, current->pid) == 0)
		return -EACCES;

	ctx->slot_id = slot_id;
	return 0;
}

unsigned long shm_slot_mmap_size(void)
{
	return SHM_SLOT_SIZE_BYTES;
}

const struct vm_operations_struct *shm_get_vm_ops(void)
{
	return &shm_vm_ops;
}

EXPORT_SYMBOL(shm_mmap_slot_ctx);
EXPORT_SYMBOL(shm_slot_mmap_size);
EXPORT_SYMBOL(shm_get_vm_ops);
