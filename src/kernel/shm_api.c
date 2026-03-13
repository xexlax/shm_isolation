/*
 * 共享内存API实现
 * 根据api.txt的功能需求实现对应接口
 */

#include "shm_core.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/errno.h>
#include <linux/random.h>
#include <linux/string.h>
#include <linux/bitmap.h>
#include <linux/sched.h>

/* 内部函数声明 */
extern int alloc_contiguous_sublots(u32 count);
extern void free_contiguous_sublots(u32 start_id, u32 count);
extern void *get_subslot_physical_addr(u32 subslot_id);
extern struct shm_pool *g_shm_pool;
extern u64 shm_check_access(u64 sbase, u64 sseed, pid_t pid);

/**
 * 通过SBase和SSeed查找Slot
 * 注意：调用者需要确保slot在使用期间不会被释放
 */
static struct shm_slot *find_slot_by_base_seed(u64 sbase, u64 sseed)
{
    int i;
    
    if (!g_shm_pool)
        return NULL;
    
    /* 遍历所有slot查找匹配的 */
    for (i = 0; i < SHM_MAX_SLOTS; i++) {
        struct shm_slot *slot = &g_shm_pool->slots[i];
        
        /* 检查base_addr和seed是否匹配 */
        if (slot->base_addr == sbase && slot->seed == sseed) {
            /* 检查refcount，确保slot仍然有效 */
            if (atomic_read(&slot->refcount) > 0) {
                return slot;
            }
        }
    }
    
    return NULL;
}

/**
 * 通过Token查找Slot
 */
static struct shm_slot *find_slot_by_token(shm_token_t token)
{
    struct rb_node *node;
    struct shm_token_slot *entry;
    
    if (!g_shm_pool)
        return NULL;
    
    node = g_shm_pool->token_tree.rb_node;
    while (node) {
        entry = rb_entry(node, struct shm_token_slot, node);
        if (token < entry->token)
            node = node->rb_left;
        else if (token > entry->token)
            node = node->rb_right;
        else {
            if (entry->slot_id < SHM_MAX_SLOTS) {
                return &g_shm_pool->slots[entry->slot_id];
            }
            return NULL;
        }
    }
    
    return NULL;
}

/**
 * 插入Token到Slot映射
 */
static int insert_token_slot(shm_token_t token, u32 slot_id)
{
    struct rb_node **new, *parent;
    struct shm_token_slot *entry, *new_entry;
    
    if (!g_shm_pool)
        return -ENODEV;
    
    new = &g_shm_pool->token_tree.rb_node;
    parent = NULL;
    
    while (*new) {
        entry = rb_entry(*new, struct shm_token_slot, node);
        parent = *new;
        if (token < entry->token)
            new = &((*new)->rb_left);
        else if (token > entry->token)
            new = &((*new)->rb_right);
        else
            return -EEXIST;  /* Token已存在 */
    }
    
    new_entry = kmalloc(sizeof(struct shm_token_slot), GFP_KERNEL);
    if (!new_entry)
        return -ENOMEM;
    
    new_entry->token = token;
    new_entry->slot_id = slot_id;
    rb_link_node(&new_entry->node, parent, new);
    rb_insert_color(&new_entry->node, &g_shm_pool->token_tree);
    
    return 0;
}

/**
 * 删除Token到Slot映射
 */
static void remove_token_slot(shm_token_t token)
{
    struct rb_node *node;
    struct shm_token_slot *entry;
    
    if (!g_shm_pool)
        return;
    
    node = g_shm_pool->token_tree.rb_node;
    while (node) {
        entry = rb_entry(node, struct shm_token_slot, node);
        if (token < entry->token)
            node = node->rb_left;
        else if (token > entry->token)
            node = node->rb_right;
        else {
            rb_erase(&entry->node, &g_shm_pool->token_tree);
            kfree(entry);
            return;
        }
    }
}

/**
 * 生成随机Seed
 */
static u64 generate_seed(void)
{
    u64 seed;
    get_random_bytes(&seed, sizeof(seed));
    return seed;
}

/**
 * 计算合法subslot数量
 */
static u32 calculate_valid_sublots(u32 total_sublots)
{
    u32 num_valid;
    
    /* 根据比例计算合法subslot数（避免浮点数运算） */
    /* SHM_VALID_SUBSLOTS_RATIO = 0.2 = 1/5 */
    num_valid = total_sublots / 5;  /* 等价于 total_sublots * 0.2 */
    
    /* 确保至少为最小值 */
    if (num_valid < SHM_VALID_SUBSLOTS_MIN)
        num_valid = SHM_VALID_SUBSLOTS_MIN;
    
    /* 确保不超过总数 */
    if (num_valid > total_sublots)
        num_valid = total_sublots;
    
    return num_valid;
}

/**
 * 生成合法subslot索引
 * 使用seed确保随机性和可重现性
 */
static int generate_valid_indices(struct shm_slot *slot)
{
    u32 i, idx;
    u64 hash;
    bool *used;
    size_t bitmap_size;
    
    if (!slot || slot->num_sublots == 0)
        return -EINVAL;
    
    /* 计算合法subslot数量 */
    slot->num_valid_sublots = calculate_valid_sublots(slot->num_sublots);
    
    if (slot->num_valid_sublots == 0 || 
        slot->num_valid_sublots > slot->num_sublots) {
        pr_err("SHM: Invalid valid subslots count: %u/%u\n",
               slot->num_valid_sublots, slot->num_sublots);
        return -EINVAL;
    }
    
    /* 分配used数组（临时） */
    used = kzalloc(slot->num_sublots * sizeof(bool), GFP_KERNEL);
    if (!used)
        return -ENOMEM;
    
    /* 分配合法索引数组 */
    slot->valid_indices = kmalloc(slot->num_valid_sublots * sizeof(u32), GFP_KERNEL);
    if (!slot->valid_indices) {
        kfree(used);
        return -ENOMEM;
    }
    
    /* 分配合法索引位图 */
    bitmap_size = BITS_TO_LONGS(slot->num_sublots) * sizeof(unsigned long);
    slot->valid_bitmap = kzalloc(bitmap_size, GFP_KERNEL);
    if (!slot->valid_bitmap) {
        kfree(slot->valid_indices);
        kfree(used);
        return -ENOMEM;
    }
    
    /* 生成M个不重复的合法索引（限制尝试次数避免软锁） */
    for (i = 0; i < slot->num_valid_sublots; i++) {
        u32 max_attempts = slot->num_sublots * 2;
        u32 attempts = 0;
        
        cond_resched();
        do {
            hash = slot->seed ^ (i * 0x9e3779b9);
            hash = hash ^ (hash >> 16);
            hash = hash ^ (hash >> 8);
            hash = hash ^ (hash >> 4);
            idx = hash % slot->num_sublots;
            if (++attempts >= max_attempts) {
                /* 哈希冲突过多，退化为线性找第一个未用 */
                for (idx = 0; idx < slot->num_sublots && used[idx]; idx++)
                    ;
                if (idx >= slot->num_sublots) {
                    kfree(used);
                    return -EINVAL;
                }
                break;
            }
        } while (used[idx]);
        
        used[idx] = true;
        slot->valid_indices[i] = idx;
        set_bit(idx, slot->valid_bitmap);
    }
    
    kfree(used);
    
    pr_info("SHM: Slot %u valid indices generated: %u/%u valid subslots\n",
            slot->slot_id, slot->num_valid_sublots, slot->num_sublots);
    
    return 0;
}

/**
 * 清理合法subslot索引
 */
static void cleanup_valid_indices(struct shm_slot *slot)
{
    if (slot->valid_indices) {
        kfree(slot->valid_indices);
        slot->valid_indices = NULL;
    }
    
    if (slot->valid_bitmap) {
        kfree(slot->valid_bitmap);
        slot->valid_bitmap = NULL;
    }
    
    slot->num_valid_sublots = 0;
}

/**
 * 验证subslot索引是否合法
 * O(1)时间复杂度（使用位图）
 */
static bool is_valid_subslot(struct shm_slot *slot, u32 idx)
{
    if (!slot || !slot->valid_bitmap)
        return false;
    
    if (idx >= slot->num_sublots)
        return false;
    
    /* 快速位图验证 */
    return test_bit(idx, slot->valid_bitmap);
}

/**
 * 初始化Slot的元数据块（第0个sub-slot）
 */
static int init_slot_metadata(struct shm_slot *slot)
{
    size_t bitmap_size;
    u32 num_sublots = slot->num_sublots;
    
    /* 元数据块逻辑上为 slot 第 0 个 sub-slot（用户态可见）；内核用独立 bitmap 避免写 vmalloc 触发缺页阻塞 */
    slot->metadata_block = (char *)slot->base_addr;
    
    bitmap_size = BITS_TO_LONGS(num_sublots) * sizeof(unsigned long);
    if (bitmap_size > slot->subslot_size) {
        pr_err("SHM: Bitmap too large for metadata block\n");
        return -EINVAL;
    }
    
    slot->subslot_bitmap = kzalloc(bitmap_size, GFP_KERNEL);
    if (!slot->subslot_bitmap)
        return -ENOMEM;
    
    /* 第 0 个 sub-slot（元数据块）标记为已使用 */
    set_bit(0, slot->subslot_bitmap);
    
    pr_info("SHM: Slot %u metadata initialized: %u subslots, bitmap_size=%zu\n",
            slot->slot_id, num_sublots, bitmap_size);
    
    return 0;
}

/**
 * Slot申请接口
 * 通过token申请Slot，内核提前完成Slot初始化
 * 返回SBase, SSeed, Idx
 */
int shm_request_slot(shm_token_t token, u32 subslot_size, 
                     struct shm_slot_info *info)
{
    struct shm_slot *slot;
    u32 slot_id;
    u32 num_sublots;
    u32 subslot_base;
    u64 seed;
    unsigned long flags;
    int ret;
    
    if (!g_shm_pool || !info)
        return -EINVAL;
    
    if (subslot_size == 0)
        subslot_size = SHM_DEFAULT_SUBSLOT_SIZE;
    
    /* 检查token是否已存在 */
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    slot = find_slot_by_token(token);
    if (slot) {
        spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
        /* Token已存在，返回已有Slot信息 */
        info->sbase = slot->base_addr;
        info->sseed = slot->seed;
        info->idx = slot->slot_id;
        info->subslot_size = slot->subslot_size;
        info->num_sublots = slot->num_sublots;
        return 0;
    }
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
    
    /* 查找空闲Slot（仅使用 SVMA 内实际可用的 slot 数） */
    for (slot_id = 0; slot_id < SHM_SVMA_NUM_SLOTS; slot_id++) {
        if (atomic_read(&g_shm_pool->slots[slot_id].refcount) == 0) {
            break;
        }
    }
    
    if (slot_id >= SHM_SVMA_NUM_SLOTS)
        return -ENOSPC;
    
    slot = &g_shm_pool->slots[slot_id];
    
    /* Slot包含多个subslot
     * 根据API文档，slot是共享内存段，包含多个固定大小的subslot
     * 默认分配SHM_DEFAULT_SLOT_SUBSLOTS个subslot
     */
    num_sublots = SHM_DEFAULT_SLOT_SUBSLOTS;
    
    /* 如果指定了subslot_size，确保至少分配1个subslot */
    if (subslot_size > 0 && num_sublots == 0) {
        num_sublots = 1;
    }
    
    /* 分配物理subslot（SMR中） */
    subslot_base = alloc_contiguous_sublots(num_sublots);
    if (subslot_base < 0)
        return -ENOSPC;
    
    /* 生成随机seed */
    seed = generate_seed();
    
    /* 申请slot的进程自动获得访问权限 */
    /* 注意：这里先不注册，等slot初始化完成后再注册 */
    
    /* 在SVMA中为slot分配虚拟地址空间 */
    {
        u64 slot_svma_base = shm_alloc_slot_svma(slot_id);
        if (slot_svma_base == 0) {
            free_contiguous_sublots(subslot_base, num_sublots);
            return -ENOSPC;
        }
        slot->base_addr = slot_svma_base;  /* Slot在SVMA中的虚拟地址 */
    }
    
    /* 初始化Slot */
    slot->slot_id = slot_id;
    slot->seed = seed;
    slot->physical_subslot_base = subslot_base;  /* 保存物理subslot起始ID */
    slot->subslot_size = subslot_size;
    slot->num_sublots = num_sublots;
    slot->token = token;
    INIT_LIST_HEAD(&slot->subslot_list);
    INIT_LIST_HEAD(&slot->slot_list);
    slot->process_tree = RB_ROOT;
    init_rwsem(&slot->lock);
    atomic_set(&slot->refcount, 1);
    slot->in_free_queue = false;
    
    /* 先生成合法 subslot 索引，供后续 GET_SUBSLOT_ADDR 等使用；映射循环需要 1:1 到虚拟位置 */
    ret = generate_valid_indices(slot);
    if (ret < 0) {
        shm_free_slot_svma(slot_id);
        free_contiguous_sublots(subslot_base, num_sublots);
        atomic_set(&slot->refcount, 0);
        return ret;
    }
    
    /* 将物理 subslot 按 1:1 映射到 SVMA（循环中让出 CPU 避免软锁） */
    {
        u32 i;
        u64 phys_addr;
        u64 virt_addr;
        
        for (i = 0; i < num_sublots; i++) {
            if (i > 0 && (i % 5) == 0)
                cond_resched();
            phys_addr = (u64)(uintptr_t)get_subslot_physical_addr(subslot_base + i);
            virt_addr = shm_map_physical_to_virtual_at(phys_addr, seed, slot_id, i);
            if (virt_addr == 0) {
                pr_err("SHM: Failed to map subslot %u to SVMA\n", i);
                for (i = 0; i < num_sublots; i++) {
                    phys_addr = (u64)(uintptr_t)get_subslot_physical_addr(subslot_base + i);
                    shm_unmap_physical(phys_addr);
                }
                cleanup_valid_indices(slot);
                shm_free_slot_svma(slot_id);
                free_contiguous_sublots(subslot_base, num_sublots);
                atomic_set(&slot->refcount, 0);
                return -ENOMEM;
            }
        }
    }
    
    /* 初始化元数据块（subslot_bitmap 等），不再在此处调用 generate_valid_indices */
    ret = init_slot_metadata(slot);
    if (ret < 0) {
        free_contiguous_sublots(subslot_base, num_sublots);
        atomic_set(&slot->refcount, 0);
        return ret;
    }
    
    /* 插入Token映射 */
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    ret = insert_token_slot(token, slot_id);
    if (ret < 0) {
        spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
        free_contiguous_sublots(subslot_base, num_sublots);
        atomic_set(&slot->refcount, 0);
        return ret;
    }
    atomic_inc(&g_shm_pool->active_slots);
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
    
    /* 申请slot的进程自动获得访问权限 */
    /* 注意：这里不自动注册，需要用户态显式调用register_seed */
    /* 这样可以支持更灵活的权限管理 */
    
    /* 返回Slot信息 */
    info->sbase = slot->base_addr;
    info->sseed = slot->seed;
    info->idx = slot_id;
    info->subslot_size = slot->subslot_size;
    info->num_sublots = slot->num_sublots;
    
    pr_info("SHM: Slot %u requested: token=%llu, sbase=%llx, sseed=%llx\n",
            slot_id, token, info->sbase, info->sseed);
    
    return 0;
}

/**
 * Sub-slot访问接口
 * Func(SBase, SSeed, Idx)获取第idx个sub-slot地址
 */
void *shm_get_subslot_addr(u64 sbase, u64 sseed, u32 idx)
{
    struct shm_slot *slot;
    void *addr;
    
    if (!g_shm_pool)
        return NULL;
    
    slot = find_slot_by_base_seed(sbase, sseed);
    if (!slot)
        return NULL;
    
    /* 检查进程访问权限 */
    {
        pid_t pid = current->pid;
        u64 process_seed = shm_check_access(sbase, sseed, pid);
        
        if (process_seed == 0) {
            pr_warn("SHM: Process %d has no access to slot (sbase=0x%016llx, sseed=0x%016llx)\n",
                    pid, sbase, sseed);
            return NULL;  /* 无权限访问 */
        }
        
        /* 验证seed是否匹配 */
        if (process_seed != sseed) {
            pr_warn("SHM: Seed mismatch for process %d: expected=0x%016llx, got=0x%016llx\n",
                    pid, process_seed, sseed);
            return NULL;  /* Seed不匹配 */
        }
    }
    
    if (idx >= slot->num_sublots)
        return NULL;
    
    /* 检查subslot_bitmap是否有效 */
    if (!slot->subslot_bitmap) {
        pr_warn("SHM: Slot %u bitmap is NULL\n", slot->slot_id);
        return NULL;
    }
    
    /* 验证索引合法性（稀疏分配策略） */
    if (!is_valid_subslot(slot, idx)) {
        pr_warn("SHM: Invalid subslot access attempt: slot=%u, idx=%u (valid=%u/%u)\n",
                slot->slot_id, idx, slot->num_valid_sublots, slot->num_sublots);
        return NULL;  /* 非法访问，返回NULL */
    }
    
    /* 计算SVMA中的虚拟地址：slot在SVMA中的基址 + subslot偏移 */
    /* slot->base_addr是slot在SVMA中的虚拟地址 */
    addr = (char *)(uintptr_t)slot->base_addr + (idx * slot->subslot_size);
    
    return addr;
}

/**
 * Sub-slot释放接口
 * Lazy模式：在bitmap中标记释放
 */
int shm_release_subslot(u64 sbase, u64 sseed, u32 idx)
{
    struct shm_slot *slot;
    
    if (!g_shm_pool)
        return -ENODEV;
    
    slot = find_slot_by_base_seed(sbase, sseed);
    if (!slot)
        return -EINVAL;
    
    if (idx == 0)
        return -EINVAL;  /* 不能释放元数据块 */
    
    if (idx >= slot->num_sublots)
        return -EINVAL;
    
    /* 验证索引合法性（稀疏分配策略） */
    if (!is_valid_subslot(slot, idx)) {
        pr_warn("SHM: Attempt to release invalid subslot: slot=%u, idx=%u\n",
                slot->slot_id, idx);
        return -EINVAL;  /* 不能释放非法subslot */
    }
    
    /* 检查subslot_bitmap是否有效 */
    if (!slot->subslot_bitmap) {
        pr_warn("SHM: Slot %u bitmap is NULL\n", slot->slot_id);
        return -EINVAL;
    }
    
    /* Lazy释放：在bitmap中标记为空闲
     * 注意：如果subslot已经是空闲状态（bit=0），也返回成功
     * 这样可以支持重复释放（幂等操作）
     */
    if (test_bit(idx, slot->subslot_bitmap)) {
        clear_bit(idx, slot->subslot_bitmap);
        pr_info("SHM: Sub-slot %u released (lazy) in slot %u\n",
                idx, slot->slot_id);
    } else {
        /* Subslot已经是空闲状态，返回成功（幂等操作） */
        pr_debug("SHM: Sub-slot %u already free in slot %u\n",
                 idx, slot->slot_id);
    }
    
    /* TODO: 实现异步回收机制 */
    
    return 0;
}

/**
 * Slot释放接口
 * 直接回收整个slot，重随机化后加入空闲队列
 */
int shm_release_slot(u64 sbase, u64 sseed)
{
    struct shm_slot *slot;
    unsigned long flags;
    u32 subslot_base;
    u64 new_seed;
    
    if (!g_shm_pool)
        return -ENODEV;
    
    slot = find_slot_by_base_seed(sbase, sseed);
    if (!slot)
        return -EINVAL;
    
    /* 验证slot状态 */
    if (slot->base_addr == 0 || slot->num_sublots == 0) {
        pr_warn("SHM: Slot %u already released or invalid\n", slot->slot_id);
        return -EINVAL;
    }
    
    /* 使用slot中保存的物理subslot_base */
    subslot_base = slot->physical_subslot_base;
    
    /* 验证subslot_base有效性 */
    if (subslot_base + slot->num_sublots > g_shm_pool->num_sublots) {
        pr_err("SHM: Invalid subslot range: base=%u, count=%u, max=%u\n",
               subslot_base, slot->num_sublots, g_shm_pool->num_sublots);
        return -EINVAL;
    }
    
    /* 在持锁外生成新 seed：get_random_bytes() 可能阻塞，不能在 spinlock 下调用 */
    new_seed = generate_seed();
    
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    
    remove_token_slot(slot->token);
    {
        u32 i;
        for (i = 0; i < slot->num_sublots; i++)
            clear_bit(subslot_base + i, g_shm_pool->bitmap);
    }
    slot->seed = new_seed;
    
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
    
    /* 以下调用会自取锁，不能在已持 pool_lock 时调用，否则死锁 */
    {
        u32 i;
        u64 phys_addr;
        for (i = 0; i < slot->num_sublots; i++) {
            phys_addr = (u64)(uintptr_t)get_subslot_physical_addr(subslot_base + i);
            shm_unmap_physical(phys_addr);
        }
    }
    shm_free_slot_svma(slot->slot_id);  /* 内部会 spin_lock(pool_lock) */
    
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    
    slot->base_addr = 0;
    slot->token = 0;
    slot->metadata_block = NULL;
    if (slot->subslot_bitmap) {
        kfree(slot->subslot_bitmap);
        slot->subslot_bitmap = NULL;
    }
    cleanup_valid_indices(slot);
    
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
    
    shm_cleanup_slot_access(slot);
    
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    
    atomic_set(&slot->refcount, 0);
    
    /* 加入空闲队列 */
    if (!list_empty(&slot->slot_list)) {
        list_del_init(&slot->slot_list);
    }
    if (!slot->in_free_queue) {
        list_add_tail(&slot->slot_list, &g_shm_pool->free_slot_queue);
        slot->in_free_queue = true;
    }
    atomic_dec(&g_shm_pool->active_slots);
    
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
    
    pr_info("SHM: Slot %u released and added to free queue\n", slot->slot_id);
    
    return 0;
}

/**
 * Slot扩展接口
 * 当一个slot用完时，申请下一个slot
 */
int shm_extend_slot(u64 sbase, u64 sseed, struct shm_slot_info *new_info)
{
    struct shm_slot *old_slot, *new_slot;
    u32 slot_id;
    u32 num_sublots;
    u32 subslot_base;
    u64 seed;
    unsigned long flags;
    int ret;
    
    if (!g_shm_pool || !new_info)
        return -EINVAL;
    
    old_slot = find_slot_by_base_seed(sbase, sseed);
    if (!old_slot)
        return -EINVAL;
    
    /* 查找空闲Slot（仅使用 SVMA 内实际可用的 slot 数） */
    for (slot_id = 0; slot_id < SHM_SVMA_NUM_SLOTS; slot_id++) {
        if (atomic_read(&g_shm_pool->slots[slot_id].refcount) == 0) {
            break;
        }
    }
    
    if (slot_id >= SHM_SVMA_NUM_SLOTS)
        return -ENOSPC;
    
    new_slot = &g_shm_pool->slots[slot_id];
    
    /* 扩展slot使用相同的subslot数量 */
    num_sublots = old_slot->num_sublots;
    if (num_sublots == 0) {
        num_sublots = SHM_DEFAULT_SLOT_SUBSLOTS;
    }
    
    /* 分配subslot */
    subslot_base = alloc_contiguous_sublots(num_sublots);
    if (subslot_base < 0)
        return -ENOSPC;
    
    /* 生成随机seed */
    seed = generate_seed();
    
    /* 在SVMA中为新slot分配虚拟地址空间 */
    {
        u64 slot_svma_base = shm_alloc_slot_svma(slot_id);
        if (slot_svma_base == 0) {
            free_contiguous_sublots(subslot_base, num_sublots);
            return -ENOSPC;
        }
        new_slot->base_addr = slot_svma_base;  /* Slot在SVMA中的虚拟地址 */
    }
    
    /* 初始化新Slot */
    new_slot->slot_id = slot_id;
    new_slot->seed = seed;
    new_slot->physical_subslot_base = subslot_base;
    new_slot->subslot_size = old_slot->subslot_size;
    new_slot->num_sublots = num_sublots;
    new_slot->token = old_slot->token;
    INIT_LIST_HEAD(&new_slot->subslot_list);
    INIT_LIST_HEAD(&new_slot->slot_list);
    new_slot->process_tree = RB_ROOT;
    init_rwsem(&new_slot->lock);
    atomic_set(&new_slot->refcount, 1);
    new_slot->in_free_queue = false;
    
    ret = generate_valid_indices(new_slot);
    if (ret < 0) {
        shm_free_slot_svma(slot_id);
        free_contiguous_sublots(subslot_base, num_sublots);
        atomic_set(&new_slot->refcount, 0);
        return ret;
    }
    
    /* 1:1 映射物理 subslot 到 SVMA */
    {
        u32 i;
        u64 phys_addr;
        u64 virt_addr;
        
        for (i = 0; i < num_sublots; i++) {
            if (i > 0 && (i % 5) == 0)
                cond_resched();
            phys_addr = (u64)(uintptr_t)get_subslot_physical_addr(subslot_base + i);
            virt_addr = shm_map_physical_to_virtual_at(phys_addr, seed, slot_id, i);
            if (virt_addr == 0) {
                pr_err("SHM: Failed to map subslot %u to SVMA (extend)\n", i);
                for (i = 0; i < num_sublots; i++) {
                    phys_addr = (u64)(uintptr_t)get_subslot_physical_addr(subslot_base + i);
                    shm_unmap_physical(phys_addr);
                }
                cleanup_valid_indices(new_slot);
                shm_free_slot_svma(slot_id);
                free_contiguous_sublots(subslot_base, num_sublots);
                atomic_set(&new_slot->refcount, 0);
                return -ENOMEM;
            }
        }
    }
    
    ret = init_slot_metadata(new_slot);
    if (ret < 0) {
        /* 清理地址映射 */
        {
            u32 i;
            u64 phys_addr;
            for (i = 0; i < num_sublots; i++) {
                phys_addr = (u64)(uintptr_t)get_subslot_physical_addr(subslot_base + i);
                shm_unmap_physical(phys_addr);
            }
        }
        shm_free_slot_svma(slot_id);
        free_contiguous_sublots(subslot_base, num_sublots);
        atomic_set(&new_slot->refcount, 0);
        return ret;
    }
    
    /* 将新Slot加入旧Slot的队列 */
    down_write(&old_slot->lock);
    list_add_tail(&new_slot->slot_list, &old_slot->slot_list);
    up_write(&old_slot->lock);
    
    atomic_inc(&g_shm_pool->active_slots);
    
    /* 返回新Slot信息 */
    new_info->sbase = new_slot->base_addr;
    new_info->sseed = new_slot->seed;
    new_info->idx = slot_id;
    new_info->subslot_size = new_slot->subslot_size;
    new_info->num_sublots = new_slot->num_sublots;
    
    pr_info("SHM: Slot extended: old=%u, new=%u\n",
            old_slot->slot_id, slot_id);
    
    return 0;
}

EXPORT_SYMBOL(shm_request_slot);
EXPORT_SYMBOL(shm_get_subslot_addr);
EXPORT_SYMBOL(shm_release_subslot);
EXPORT_SYMBOL(shm_release_slot);
EXPORT_SYMBOL(shm_extend_slot);

