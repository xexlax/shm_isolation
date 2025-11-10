/*
 * 内存分配器模块
 * 实现多级内存分配器，借鉴jemalloc/tcmalloc设计
 * 快速路径优化（< 300 cycle目标）
 */

#include "shm_core.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/errno.h>
#include <linux/random.h>

/* 分配器内部函数声明 */
extern int alloc_contiguous_sublots(u32 count);
extern void free_contiguous_sublots(u32 start_id, u32 count);
extern void *get_subslot_physical_addr(u32 subslot_id);
extern struct shm_pool *g_shm_pool;

/* Handle编码格式: [slot_id:32][subslot_base:32] */
#define HANDLE_SLOT_ID(handle)    ((u32)((handle) >> 32))
#define HANDLE_SUBSLOT_BASE(handle) ((u32)((handle) & 0xFFFFFFFF))
#define MAKE_HANDLE(slot_id, subslot_base) \
    (((u64)(slot_id) << 32) | (u32)(subslot_base))

/* 快速路径：小分配直接使用单个subslot */
#define FAST_PATH_SIZE_THRESHOLD  SHM_SUBSLOT_SIZE

/**
 * 查找空闲的slot
 * 返回slot_id，失败返回负数
 */
static int find_free_slot(void)
{
    int i;
    
    if (!g_shm_pool)
        return -ENODEV;
    
    /* 查找第一个引用计数为0的slot */
    for (i = 0; i < SHM_MAX_SLOTS; i++) {
        if (atomic_read(&g_shm_pool->slots[i].refcount) == 0) {
            return i;
        }
    }
    
    return -ENOSPC;
}

/**
 * 初始化slot结构
 */
static int init_slot(u32 slot_id, u32 subslot_base, u32 num_sublots, pid_t pid)
{
    struct shm_slot *slot;
    struct shm_subslot *subslot;
    void *phys_addr;
    int i;
    
    if (slot_id >= SHM_MAX_SLOTS)
        return -EINVAL;
    
    slot = &g_shm_pool->slots[slot_id];
    
    /* 初始化slot */
    slot->slot_id = slot_id;
    slot->num_sublots = num_sublots;
    slot->base_addr = (u64)(uintptr_t)get_subslot_physical_addr(subslot_base);
    INIT_LIST_HEAD(&slot->subslot_list);
    slot->process_tree = RB_ROOT;
    init_rwsem(&slot->lock);
    atomic_set(&slot->refcount, 1);
    
    /* 生成随机seed（暂不实现随机化，先设为0） */
    slot->seed = 0;
    
    /* 创建subslot结构并加入链表 */
    for (i = 0; i < num_sublots; i++) {
        subslot = kmalloc(sizeof(struct shm_subslot), GFP_KERNEL);
        if (!subslot) {
            /* 分配失败，清理已分配的subslot结构 */
            struct shm_subslot *tmp, *next;
            list_for_each_entry_safe(tmp, next, &slot->subslot_list, list) {
                list_del(&tmp->list);
                kfree(tmp);
            }
            return -ENOMEM;
        }
        
        subslot->subslot_id = subslot_base + i;
        phys_addr = get_subslot_physical_addr(subslot->subslot_id);
        subslot->physical_addr = (u64)(uintptr_t)phys_addr;
        subslot->virtual_addr = subslot->physical_addr;  /* 暂不随机化 */
        subslot->slot_id = slot_id;
        atomic_set(&subslot->refcount, 1);
        
        list_add_tail(&subslot->list, &slot->subslot_list);
    }
    
    atomic_inc(&g_shm_pool->active_slots);
    
    return 0;
}

/**
 * 清理slot结构
 */
static void cleanup_slot(u32 slot_id)
{
    struct shm_slot *slot;
    struct shm_subslot *subslot, *next;
    u32 subslot_base = 0;
    
    if (slot_id >= SHM_MAX_SLOTS)
        return;
    
    slot = &g_shm_pool->slots[slot_id];
    
    /* 从第一个subslot获取subslot_base */
    if (!list_empty(&slot->subslot_list)) {
        subslot = list_first_entry(&slot->subslot_list, 
                                   struct shm_subslot, list);
        subslot_base = subslot->subslot_id;
    }
    
    /* 释放所有subslot结构 */
    list_for_each_entry_safe(subslot, next, &slot->subslot_list, list) {
        list_del(&subslot->list);
        kfree(subslot);
    }
    
    /* 释放subslot内存 */
    if (subslot_base > 0) {
        free_contiguous_sublots(subslot_base, slot->num_sublots);
    }
    
    atomic_set(&slot->refcount, 0);
    atomic_dec(&g_shm_pool->active_slots);
}

/**
 * 根据大小计算需要的subslot数量
 */
static inline u32 calc_num_sublots(u64 size)
{
    return (size + SHM_SUBSLOT_SIZE - 1) / SHM_SUBSLOT_SIZE;
}

/**
 * 分配共享内存
 * 借鉴jemalloc/tcmalloc的多级分配策略
 */
shm_handle_t shm_alloc(u64 size, pid_t pid)
{
    u32 num_sublots;
    u32 subslot_base;
    int slot_id;
    int ret;
    
    if (!g_shm_pool || size == 0)
        return 0;
    
    /* 计算需要的subslot数量 */
    num_sublots = calc_num_sublots(size);
    
    if (num_sublots == 0 || num_sublots > g_shm_pool->num_sublots)
        return 0;
    
    /* 快速路径：小分配（单个subslot） */
    if (size <= FAST_PATH_SIZE_THRESHOLD && num_sublots == 1) {
        subslot_base = alloc_contiguous_sublots(1);
        if (subslot_base < 0)
            return 0;
        
        /* 查找空闲slot */
        slot_id = find_free_slot();
        if (slot_id < 0) {
            free_contiguous_sublots(subslot_base, 1);
            return 0;
        }
        
        /* 初始化slot */
        ret = init_slot(slot_id, subslot_base, 1, pid);
        if (ret < 0) {
            free_contiguous_sublots(subslot_base, 1);
            return 0;
        }
        
        return MAKE_HANDLE(slot_id, subslot_base);
    }
    
    /* 慢速路径：大分配（多个subslot） */
    subslot_base = alloc_contiguous_sublots(num_sublots);
    if (subslot_base < 0)
        return 0;
    
    slot_id = find_free_slot();
    if (slot_id < 0) {
        free_contiguous_sublots(subslot_base, num_sublots);
        return 0;
    }
    
    ret = init_slot(slot_id, subslot_base, num_sublots, pid);
    if (ret < 0) {
        free_contiguous_sublots(subslot_base, num_sublots);
        return 0;
    }
    
    return MAKE_HANDLE(slot_id, subslot_base);
}

/**
 * 释放共享内存
 */
int shm_free(shm_handle_t handle, pid_t pid)
{
    u32 slot_id;
    struct shm_slot *slot;
    
    if (!handle || !g_shm_pool)
        return -EINVAL;
    
    slot_id = HANDLE_SLOT_ID(handle);
    if (slot_id >= SHM_MAX_SLOTS)
        return -EINVAL;
    
    slot = &g_shm_pool->slots[slot_id];
    
    /* 检查slot是否有效 */
    if (atomic_read(&slot->refcount) == 0)
        return -EINVAL;
    
    /* 减少引用计数 */
    if (atomic_dec_and_test(&slot->refcount)) {
        /* 最后一个引用，清理slot */
        cleanup_slot(slot_id);
    }
    
    return 0;
}

/**
 * 获取共享内存的虚拟地址
 * 当前实现：直接返回物理地址（暂不实现随机化）
 */
void *shm_get_address(shm_handle_t handle, pid_t pid)
{
    u32 slot_id;
    struct shm_slot *slot;
    
    if (!handle || !g_shm_pool)
        return NULL;
    
    slot_id = HANDLE_SLOT_ID(handle);
    if (slot_id >= SHM_MAX_SLOTS)
        return NULL;
    
    slot = &g_shm_pool->slots[slot_id];
    
    /* 检查slot是否有效 */
    if (atomic_read(&slot->refcount) == 0)
        return NULL;
    
    /* TODO: 检查进程权限（在实现access_control后） */
    
    /* 返回虚拟地址（当前等于物理地址） */
    return (void *)(uintptr_t)slot->base_addr;
}

EXPORT_SYMBOL(shm_alloc);
EXPORT_SYMBOL(shm_free);
EXPORT_SYMBOL(shm_get_address);
