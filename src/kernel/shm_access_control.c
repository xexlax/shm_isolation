/*
 * 访问权限管理模块
 * 实现进程-Slot权限映射和Seed分发机制
 */

#include "shm_core.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/errno.h>
#include <linux/rbtree.h>
#include <linux/sched.h>

/* 内部函数声明 */
static struct shm_process_access *find_process_access(struct shm_slot *slot, pid_t pid);
static int insert_process_access(struct shm_slot *slot, pid_t pid, u64 seed);
static void remove_process_access(struct shm_slot *slot, pid_t pid);

/**
 * 查找进程访问权限
 */
static struct shm_process_access *find_process_access(struct shm_slot *slot, pid_t pid)
{
    struct rb_node *node;
    struct shm_process_access *entry;
    
    if (!slot)
        return NULL;
    
    node = slot->process_tree.rb_node;
    while (node) {
        entry = rb_entry(node, struct shm_process_access, node);
        
        if (pid < entry->pid)
            node = node->rb_left;
        else if (pid > entry->pid)
            node = node->rb_right;
        else
            return entry;  /* 找到 */
    }
    
    return NULL;  /* 未找到 */
}

/**
 * 插入进程访问权限
 */
static int insert_process_access(struct shm_slot *slot, pid_t pid, u64 seed)
{
    struct rb_node **new, *parent;
    struct shm_process_access *entry, *new_entry;
    
    if (!slot)
        return -EINVAL;
    
    /* 检查是否已存在 */
    entry = find_process_access(slot, pid);
    if (entry) {
        /* 已存在，更新seed */
        entry->seed = seed;
        pr_info("SHM: Updated seed for pid=%d, slot=%u\n", pid, slot->slot_id);
        return 0;
    }
    
    /* 创建新的访问权限结构 */
    new_entry = kmalloc(sizeof(*new_entry), GFP_KERNEL);
    if (!new_entry)
        return -ENOMEM;
    
    new_entry->pid = pid;
    new_entry->slot_id = slot->slot_id;
    new_entry->seed = seed;
    
    /* 插入到红黑树 */
    new = &slot->process_tree.rb_node;
    parent = NULL;
    
    while (*new) {
        entry = rb_entry(*new, struct shm_process_access, node);
        parent = *new;
        
        if (pid < entry->pid)
            new = &((*new)->rb_left);
        else if (pid > entry->pid)
            new = &((*new)->rb_right);
        else {
            /* 不应该到这里（已检查过） */
            kfree(new_entry);
            return -EINVAL;
        }
    }
    
    rb_link_node(&new_entry->node, parent, new);
    rb_insert_color(&new_entry->node, &slot->process_tree);
    
    pr_info("SHM: Registered access for pid=%d, slot=%u, seed=0x%016llx\n",
            pid, slot->slot_id, seed);
    
    return 0;
}

/**
 * 删除进程访问权限
 */
static void remove_process_access(struct shm_slot *slot, pid_t pid)
{
    struct shm_process_access *entry;
    
    if (!slot)
        return;
    
    entry = find_process_access(slot, pid);
    if (entry) {
        rb_erase(&entry->node, &slot->process_tree);
        kfree(entry);
        pr_info("SHM: Unregistered access for pid=%d, slot=%u\n", pid, slot->slot_id);
    }
}

/**
 * 注册seed（进程持有seed）
 * 进程通过此接口注册对某个slot的访问权限
 */
int shm_register_seed(u64 sbase, u64 sseed, pid_t pid)
{
    struct shm_slot *slot;
    int ret;
    
    if (!g_shm_pool)
        return -ENODEV;
    
    /* 查找slot */
    slot = NULL;
    {
        int i;
        for (i = 0; i < SHM_MAX_SLOTS; i++) {
            if (g_shm_pool->slots[i].base_addr == sbase &&
                g_shm_pool->slots[i].seed == sseed) {
                slot = &g_shm_pool->slots[i];
                break;
            }
        }
    }
    
    if (!slot || atomic_read(&slot->refcount) == 0) {
        pr_warn("SHM: Slot not found for sbase=0x%016llx, sseed=0x%016llx\n",
                sbase, sseed);
        return -EINVAL;
    }
    
    /* 验证seed是否匹配 */
    if (slot->seed != sseed) {
        pr_warn("SHM: Seed mismatch for slot %u\n", slot->slot_id);
        return -EINVAL;
    }
    
    /* 插入进程访问权限 */
    down_write(&slot->lock);
    ret = insert_process_access(slot, pid, sseed);
    up_write(&slot->lock);
    
    return ret;
}

/**
 * 注销seed（进程释放seed）
 */
int shm_unregister_seed(u64 sbase, u64 sseed, pid_t pid)
{
    struct shm_slot *slot;
    
    if (!g_shm_pool)
        return -ENODEV;
    
    /* 查找slot */
    slot = NULL;
    {
        int i;
        for (i = 0; i < SHM_MAX_SLOTS; i++) {
            if (g_shm_pool->slots[i].base_addr == sbase &&
                g_shm_pool->slots[i].seed == sseed) {
                slot = &g_shm_pool->slots[i];
                break;
            }
        }
    }
    
    if (!slot)
        return -EINVAL;
    
    /* 删除进程访问权限 */
    down_write(&slot->lock);
    remove_process_access(slot, pid);
    up_write(&slot->lock);
    
    return 0;
}

/**
 * 检查进程是否有权限访问slot
 * 返回进程的seed（如果有权访问），否则返回0
 */
u64 shm_check_access(u64 sbase, u64 sseed, pid_t pid)
{
    struct shm_slot *slot;
    struct shm_process_access *access;
    u64 process_seed = 0;
    
    if (!g_shm_pool)
        return 0;
    
    /* 查找slot */
    slot = NULL;
    {
        int i;
        for (i = 0; i < SHM_MAX_SLOTS; i++) {
            if (g_shm_pool->slots[i].base_addr == sbase &&
                g_shm_pool->slots[i].seed == sseed) {
                slot = &g_shm_pool->slots[i];
                break;
            }
        }
    }
    
    if (!slot || atomic_read(&slot->refcount) == 0)
        return 0;
    
    /* 查找进程访问权限 */
    down_read(&slot->lock);
    access = find_process_access(slot, pid);
    if (access) {
        process_seed = access->seed;
    }
    up_read(&slot->lock);
    
    return process_seed;
}

/**
 * 清理slot的所有进程访问权限（slot释放时调用）
 */
void shm_cleanup_slot_access(struct shm_slot *slot)
{
    struct rb_node *node;
    
    if (!slot)
        return;
    
    down_write(&slot->lock);
    
    /* 清理所有进程访问权限 */
    while ((node = rb_first(&slot->process_tree))) {
        struct shm_process_access *entry = rb_entry(node, struct shm_process_access, node);
        rb_erase(node, &slot->process_tree);
        kfree(entry);
    }
    
    up_write(&slot->lock);
}

EXPORT_SYMBOL(shm_register_seed);
EXPORT_SYMBOL(shm_unregister_seed);
EXPORT_SYMBOL(shm_check_access);
EXPORT_SYMBOL(shm_cleanup_slot_access);
