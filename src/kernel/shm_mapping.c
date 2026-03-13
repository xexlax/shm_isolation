/*
 * 地址随机化映射模块
 * 实现将连续的物理内存地址映射到虚拟内存SVMA中不同slot的合法subslot位置
 */

#include "shm_core.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/errno.h>
#include <linux/random.h>
#include <linux/rbtree.h>
#include <linux/spinlock.h>
#include <linux/bitmap.h>

/* 物理地址到虚拟地址的映射结构 */
struct shm_addr_mapping {
    u64 physical_addr;           /* 物理地址 */
    u64 virtual_addr;            /* 虚拟地址（映射后的） */
    u32 slot_id;                 /* 目标slot ID */
    u32 subslot_idx;             /* 目标subslot索引 */
    struct rb_node node;         /* 红黑树节点（按物理地址） */
};

/* 虚拟地址到物理地址的反向映射结构 */
struct shm_addr_reverse_mapping {
    u64 virtual_addr;            /* 虚拟地址 */
    u64 physical_addr;           /* 物理地址 */
    u32 slot_id;                 /* 所属slot ID */
    u32 subslot_idx;             /* subslot索引 */
    struct rb_node node;         /* 红黑树节点（按虚拟地址） */
};

/* 全局映射表 */
static struct rb_root physical_to_virtual_tree = RB_ROOT;
static struct rb_root virtual_to_physical_tree = RB_ROOT;
static DEFINE_SPINLOCK(mapping_lock);

/* 内部函数声明 */
static struct shm_slot *find_slot_by_id(u32 slot_id);
static u32 find_valid_subslot_in_slot(struct shm_slot *slot, u32 start_idx);
static u64 calculate_sparse_virtual_addr(u64 physical_addr, u64 seed, 
                                         u32 slot_id, u32 subslot_idx);

/**
 * 根据slot_id查找slot
 */
static struct shm_slot *find_slot_by_id(u32 slot_id)
{
    if (!g_shm_pool || slot_id >= SHM_MAX_SLOTS)
        return NULL;
    
    return &g_shm_pool->slots[slot_id];
}

/**
 * 在slot中查找一个合法的subslot（从start_idx开始）
 * 返回合法subslot的索引，如果找不到返回UINT_MAX
 */
static u32 find_valid_subslot_in_slot(struct shm_slot *slot, u32 start_idx)
{
    u32 i;
    
    if (!slot || !slot->valid_bitmap)
        return UINT_MAX;
    
    /* 从start_idx开始查找下一个合法subslot */
    for (i = start_idx; i < slot->num_sublots; i++) {
        if (test_bit(i, slot->valid_bitmap)) {
            return i;
        }
    }
    
    /* 如果没找到，从头开始查找 */
    for (i = 0; i < start_idx && i < slot->num_sublots; i++) {
        if (test_bit(i, slot->valid_bitmap)) {
            return i;
        }
    }
    
    return UINT_MAX;
}

/**
 * 计算SVMA中slot的虚拟地址范围
 * 每个slot在SVMA中占据一段连续的虚拟地址空间
 */
static u64 calculate_slot_svma_base(u32 slot_id)
{
    u64 svma_base;
    u64 slot_size;
    
    if (!g_shm_pool || !g_shm_pool->svma_base)
        return 0;
    
    svma_base = (u64)(uintptr_t)g_shm_pool->svma_base;
    slot_size = SHM_DEFAULT_SLOT_SUBSLOTS * SHM_DEFAULT_SUBSLOT_SIZE;
    
    /* Slot在SVMA中的地址：svma_base + slot_id * slot_size */
    return svma_base + (slot_id * slot_size);
}

/**
 * 计算稀疏虚拟地址
 * 使用seed和slot信息生成随机化的虚拟地址
 * 虚拟地址指向SVMA中目标slot的合法subslot
 */
static u64 calculate_sparse_virtual_addr(u64 physical_addr, u64 seed, 
                                         u32 slot_id, u32 subslot_idx)
{
    u64 hash;
    u64 slot_svma_base;
    u64 virtual_addr;
    struct shm_slot *slot;
    
    if (!g_shm_pool)
        return 0;
    
    slot = find_slot_by_id(slot_id);
    if (!slot)
        return 0;
    
    /* 计算slot在SVMA中的基址 */
    slot_svma_base = calculate_slot_svma_base(slot_id);
    if (slot_svma_base == 0)
        return 0;
    
    /* 使用哈希函数生成随机偏移（确保稀疏分布） */
    hash = physical_addr;
    hash = hash ^ (seed << 32) ^ (seed >> 32);
    hash = hash ^ (slot_id * 0x9e3779b9);
    hash = hash ^ (subslot_idx * 0x517cc1b7);
    hash = hash ^ (hash >> 16);
    hash = hash ^ (hash >> 8);
    hash = hash ^ (hash >> 4);
    
    /* 计算虚拟地址：SVMA中slot的基址 + subslot_offset + 小范围随机偏移 */
    /* 虚拟地址指向SVMA中slot的第subslot_idx个合法subslot */
    virtual_addr = slot_svma_base + 
                   (subslot_idx * slot->subslot_size) +
                   (hash % (slot->subslot_size / 16));  /* 小范围随机偏移，确保稀疏 */
    
    return virtual_addr;
}

/**
 * 插入物理地址到虚拟地址的映射
 */
static int insert_physical_mapping(u64 physical_addr, u64 virtual_addr,
                                    u32 slot_id, u32 subslot_idx)
{
    struct shm_addr_mapping *mapping;
    struct rb_node **new, *parent;
    
    mapping = kmalloc(sizeof(*mapping), GFP_KERNEL);
    if (!mapping)
        return -ENOMEM;
    
    mapping->physical_addr = physical_addr;
    mapping->virtual_addr = virtual_addr;
    mapping->slot_id = slot_id;
    mapping->subslot_idx = subslot_idx;
    
    /* 插入到物理地址树 */
    new = &physical_to_virtual_tree.rb_node;
    parent = NULL;
    
    while (*new) {
        struct shm_addr_mapping *entry = rb_entry(*new, struct shm_addr_mapping, node);
        parent = *new;
        
        if (physical_addr < entry->physical_addr)
            new = &((*new)->rb_left);
        else if (physical_addr > entry->physical_addr)
            new = &((*new)->rb_right);
        else {
            /* 已存在，更新 */
            kfree(mapping);
            entry->virtual_addr = virtual_addr;
            entry->slot_id = slot_id;
            entry->subslot_idx = subslot_idx;
            return 0;
        }
    }
    
    rb_link_node(&mapping->node, parent, new);
    rb_insert_color(&mapping->node, &physical_to_virtual_tree);
    
    return 0;
}

/**
 * 插入虚拟地址到物理地址的反向映射
 */
static int insert_virtual_mapping(u64 virtual_addr, u64 physical_addr,
                                  u32 slot_id, u32 subslot_idx)
{
    struct shm_addr_reverse_mapping *mapping;
    struct rb_node **new, *parent;
    
    mapping = kmalloc(sizeof(*mapping), GFP_KERNEL);
    if (!mapping)
        return -ENOMEM;
    
    mapping->virtual_addr = virtual_addr;
    mapping->physical_addr = physical_addr;
    mapping->slot_id = slot_id;
    mapping->subslot_idx = subslot_idx;
    
    /* 插入到虚拟地址树 */
    new = &virtual_to_physical_tree.rb_node;
    parent = NULL;
    
    while (*new) {
        struct shm_addr_reverse_mapping *entry = 
            rb_entry(*new, struct shm_addr_reverse_mapping, node);
        parent = *new;
        
        if (virtual_addr < entry->virtual_addr)
            new = &((*new)->rb_left);
        else if (virtual_addr > entry->virtual_addr)
            new = &((*new)->rb_right);
        else {
            /* 已存在，更新 */
            kfree(mapping);
            entry->physical_addr = physical_addr;
            entry->slot_id = slot_id;
            entry->subslot_idx = subslot_idx;
            return 0;
        }
    }
    
    rb_link_node(&mapping->node, parent, new);
    rb_insert_color(&mapping->node, &virtual_to_physical_tree);
    
    return 0;
}

/**
 * 将物理地址映射到SVMA中的虚拟地址
 * 映射到指定slot的合法subslot位置
 * 
 * @param physical_addr: 物理地址（SMR中）
 * @param seed: 随机化种子
 * @param target_slot_id: 目标slot ID（如果为UINT_MAX，则随机选择）
 * @return: 映射后的虚拟地址（SVMA中），失败返回0
 */
u64 shm_map_physical_to_virtual(u64 physical_addr, u64 seed, u32 target_slot_id)
{
    struct shm_slot *target_slot;
    u32 slot_id, subslot_idx;
    u64 virtual_addr;
    u64 hash;
    unsigned long flags;
    int ret;
    
    if (!g_shm_pool)
        return 0;
    
    /* 计算物理地址相对于pool基址的偏移 */
    u64 pool_base = (u64)(uintptr_t)g_shm_pool->physical_base;
    if (physical_addr < pool_base)
        return 0;
    
    u64 offset = physical_addr - pool_base;
    if (offset >= g_shm_pool->pool_size)
        return 0;
    
    /* 使用seed和物理地址计算目标slot和subslot */
    hash = physical_addr;
    hash = hash ^ (seed << 32) ^ (seed >> 32);
    hash = hash ^ (hash >> 16) ^ (hash >> 8) ^ (hash >> 4);
    
    /* 选择目标slot */
    if (target_slot_id == UINT_MAX) {
        /* 随机选择slot（确保slot存在且活跃） */
        slot_id = hash % SHM_SVMA_NUM_SLOTS;
        
        /* 查找一个活跃的slot（最多尝试 SHM_SVMA_NUM_SLOTS 次） */
        {
            u32 attempts = 0;
            while (attempts < SHM_SVMA_NUM_SLOTS) {
                target_slot = find_slot_by_id(slot_id);
                if (target_slot && atomic_read(&target_slot->refcount) > 0 &&
                    target_slot->valid_bitmap) {
                    break;  /* 找到活跃slot */
                }
                slot_id = (slot_id + 1) % SHM_SVMA_NUM_SLOTS;
                attempts++;
            }
            
            if (attempts >= SHM_SVMA_NUM_SLOTS || !target_slot ||
                atomic_read(&target_slot->refcount) == 0) {
                pr_warn("SHM: No active slot found for mapping\n");
                return 0;
            }
        }
    } else {
        /* 使用指定的slot */
        slot_id = target_slot_id;
        target_slot = find_slot_by_id(slot_id);
        if (!target_slot || atomic_read(&target_slot->refcount) == 0 ||
            !target_slot->valid_bitmap) {
            pr_warn("SHM: Invalid target slot %u for mapping\n", slot_id);
            return 0;
        }
    }
    
    /* 在目标slot中查找合法subslot */
    {
        u32 start_idx = (hash >> 16) % target_slot->num_sublots;
        subslot_idx = find_valid_subslot_in_slot(target_slot, start_idx);
        
        if (subslot_idx == UINT_MAX) {
            pr_warn("SHM: No valid subslot found in slot %u\n", slot_id);
            return 0;
        }
    }
    
    /* 计算虚拟地址 */
    virtual_addr = calculate_sparse_virtual_addr(physical_addr, seed, 
                                                 slot_id, subslot_idx);
    
    if (virtual_addr == 0) {
        pr_err("SHM: Failed to calculate virtual address\n");
        return 0;
    }
    
    /* 插入映射表 */
    spin_lock_irqsave(&mapping_lock, flags);
    
    ret = insert_physical_mapping(physical_addr, virtual_addr, 
                                  slot_id, subslot_idx);
    if (ret < 0) {
        spin_unlock_irqrestore(&mapping_lock, flags);
        pr_err("SHM: Failed to insert physical mapping\n");
        return 0;
    }
    
    ret = insert_virtual_mapping(virtual_addr, physical_addr,
                                 slot_id, subslot_idx);
    if (ret < 0) {
        spin_unlock_irqrestore(&mapping_lock, flags);
        pr_err("SHM: Failed to insert virtual mapping\n");
        return 0;
    }
    
    spin_unlock_irqrestore(&mapping_lock, flags);
    
    pr_debug("SHM: Mapped phys=0x%llx to virt=0x%llx (slot=%u, subslot=%u)\n",
             physical_addr, virtual_addr, slot_id, subslot_idx);
    
    return virtual_addr;
}

/**
 * 将物理地址映射到 SVMA 中指定 slot 的指定 subslot 位置（1:1 初始化用）
 * 不依赖 valid_bitmap，用于 slot 申请时的初始映射。
 */
u64 shm_map_physical_to_virtual_at(u64 physical_addr, u64 seed, u32 slot_id, u32 subslot_idx)
{
    u64 virtual_addr;
    unsigned long flags;
    int ret;
    struct shm_slot *slot;

    if (!g_shm_pool)
        return 0;
    slot = find_slot_by_id(slot_id);
    if (!slot || subslot_idx >= slot->num_sublots)
        return 0;

    virtual_addr = calculate_sparse_virtual_addr(physical_addr, seed, slot_id, subslot_idx);
    if (virtual_addr == 0)
        return 0;

    spin_lock_irqsave(&mapping_lock, flags);
    ret = insert_physical_mapping(physical_addr, virtual_addr, slot_id, subslot_idx);
    if (ret < 0) {
        spin_unlock_irqrestore(&mapping_lock, flags);
        return 0;
    }
    ret = insert_virtual_mapping(virtual_addr, physical_addr, slot_id, subslot_idx);
    if (ret < 0) {
        spin_unlock_irqrestore(&mapping_lock, flags);
        return 0;
    }
    spin_unlock_irqrestore(&mapping_lock, flags);
    return virtual_addr;
}

/**
 * 根据虚拟地址查找物理地址
 * 
 * @param virtual_addr: 虚拟地址
 * @return: 物理地址，失败返回0
 */
u64 shm_map_virtual_to_physical(u64 virtual_addr)
{
    struct rb_node *node;
    struct shm_addr_reverse_mapping *entry;
    unsigned long flags;
    u64 physical_addr = 0;
    
    if (!g_shm_pool)
        return 0;
    
    spin_lock_irqsave(&mapping_lock, flags);
    
    node = virtual_to_physical_tree.rb_node;
    while (node) {
        entry = rb_entry(node, struct shm_addr_reverse_mapping, node);
        
        if (virtual_addr < entry->virtual_addr)
            node = node->rb_left;
        else if (virtual_addr > entry->virtual_addr)
            node = node->rb_right;
        else {
            physical_addr = entry->physical_addr;
            break;
        }
    }
    
    spin_unlock_irqrestore(&mapping_lock, flags);
    
    return physical_addr;
}

/**
 * 移除物理地址映射
 */
void shm_unmap_physical(u64 physical_addr)
{
    struct rb_node *node;
    struct shm_addr_mapping *entry;
    unsigned long flags;
    
    spin_lock_irqsave(&mapping_lock, flags);
    
    node = physical_to_virtual_tree.rb_node;
    while (node) {
        entry = rb_entry(node, struct shm_addr_mapping, node);
        
        if (physical_addr < entry->physical_addr)
            node = node->rb_left;
        else if (physical_addr > entry->physical_addr)
            node = node->rb_right;
        else {
            /* 找到映射，删除 */
            u64 virtual_addr = entry->virtual_addr;
            
            /* 从物理地址树删除 */
            rb_erase(&entry->node, &physical_to_virtual_tree);
            
            /* 从虚拟地址树删除 */
            {
                struct rb_node *vnode = virtual_to_physical_tree.rb_node;
                while (vnode) {
                    struct shm_addr_reverse_mapping *ventry = 
                        rb_entry(vnode, struct shm_addr_reverse_mapping, node);
                    
                    if (virtual_addr < ventry->virtual_addr)
                        vnode = vnode->rb_left;
                    else if (virtual_addr > ventry->virtual_addr)
                        vnode = vnode->rb_right;
                    else {
                        rb_erase(&ventry->node, &virtual_to_physical_tree);
                        kfree(ventry);
                        break;
                    }
                }
            }
            
            kfree(entry);
            break;
        }
    }
    
    spin_unlock_irqrestore(&mapping_lock, flags);
}

/**
 * 清理所有映射
 */
void shm_mapping_cleanup(void)
{
    struct rb_node *node;
    unsigned long flags;
    
    spin_lock_irqsave(&mapping_lock, flags);
    
    /* 清理物理地址树 */
    while ((node = rb_first(&physical_to_virtual_tree))) {
        struct shm_addr_mapping *entry = rb_entry(node, struct shm_addr_mapping, node);
        rb_erase(node, &physical_to_virtual_tree);
        kfree(entry);
    }
    
    /* 清理虚拟地址树 */
    while ((node = rb_first(&virtual_to_physical_tree))) {
        struct shm_addr_reverse_mapping *entry = 
            rb_entry(node, struct shm_addr_reverse_mapping, node);
        rb_erase(node, &virtual_to_physical_tree);
        kfree(entry);
    }
    
    spin_unlock_irqrestore(&mapping_lock, flags);
    
    pr_info("SHM: Address mapping cleanup completed\n");
}

/**
 * 在SVMA中为slot分配虚拟地址空间
 */
u64 shm_alloc_slot_svma(u32 slot_id)
{
    unsigned long flags;
    u64 slot_svma_base;
    
    if (!g_shm_pool || !g_shm_pool->svma_base || slot_id >= SHM_SVMA_NUM_SLOTS)
        return 0;
    
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    
    /* 检查slot是否已经在SVMA中分配 */
    if (test_bit(slot_id, g_shm_pool->svma_bitmap)) {
        spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
        /* 已分配，返回基址 */
        return calculate_slot_svma_base(slot_id);
    }
    
    /* 分配slot在SVMA中的虚拟地址空间 */
    set_bit(slot_id, g_shm_pool->svma_bitmap);
    slot_svma_base = calculate_slot_svma_base(slot_id);
    
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
    
    pr_info("SHM: Allocated SVMA for slot %u: base=0x%llx\n", 
            slot_id, slot_svma_base);
    
    return slot_svma_base;
}

/**
 * 释放SVMA中slot的虚拟地址空间
 */
void shm_free_slot_svma(u32 slot_id)
{
    unsigned long flags;
    
    if (!g_shm_pool || !g_shm_pool->svma_bitmap || slot_id >= SHM_SVMA_NUM_SLOTS)
        return;
    
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    
    if (test_bit(slot_id, g_shm_pool->svma_bitmap)) {
        clear_bit(slot_id, g_shm_pool->svma_bitmap);
        pr_info("SHM: Freed SVMA for slot %u\n", slot_id);
    }
    
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
}

EXPORT_SYMBOL(shm_map_physical_to_virtual);
EXPORT_SYMBOL(shm_map_virtual_to_physical);
EXPORT_SYMBOL(shm_unmap_physical);
EXPORT_SYMBOL(shm_mapping_cleanup);
EXPORT_SYMBOL(shm_alloc_slot_svma);
EXPORT_SYMBOL(shm_free_slot_svma);
