/*
 * 共享内存池管理模块
 * 负责物理内存的预分配和基础管理
 */

#include "shm_core.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/errno.h>
#include <linux/gfp.h>
#include <linux/highmem.h>

/* 全局共享内存池 */
struct shm_pool *g_shm_pool = NULL;

/* 用于记录分配的页，以便清理时释放 */
#define MAX_PAGE_CHUNKS 256
static struct {
    void *virt_addr;
    unsigned long phys_addr;
    unsigned int order;
    unsigned int num_pages;
} page_chunks[MAX_PAGE_CHUNKS];
static unsigned int num_chunks = 0;

/**
 * 初始化共享内存池
 * 分配连续的物理内存区域（SMR）
 */
int shm_pool_init(void)
{
    u32 num_sublots;
    size_t bitmap_size;
    
    pr_info("SHM: Initializing shared memory pool...\n");
    
    /* 分配共享内存池结构 */
    g_shm_pool = kzalloc(sizeof(struct shm_pool), GFP_KERNEL);
    if (!g_shm_pool) {
        pr_err("SHM: Failed to allocate pool structure\n");
        return -ENOMEM;
    }
    
    /* 计算subslot数量（基于默认subslot大小） */
    num_sublots = SHM_POOL_SIZE / SHM_DEFAULT_SUBSLOT_SIZE;
    g_shm_pool->num_sublots = num_sublots;
    g_shm_pool->pool_size = SHM_POOL_SIZE;
    
    /* 分配BitMap */
    bitmap_size = BITS_TO_LONGS(num_sublots) * sizeof(unsigned long);
    g_shm_pool->bitmap = kzalloc(bitmap_size, GFP_KERNEL);
    if (!g_shm_pool->bitmap) {
        pr_err("SHM: Failed to allocate bitmap\n");
        kfree(g_shm_pool);
        return -ENOMEM;
    }
    
    /* 分配连续物理内存区域
     * 策略：尝试分配大块连续内存，失败则分块分配
     */
    {
        unsigned long total_pages = SHM_POOL_SIZE >> PAGE_SHIFT;
        unsigned int max_order = get_order(SHM_POOL_SIZE);
        void *virt_base = NULL;
        unsigned long phys_base = 0;
        int i;
        
        pr_info("SHM: Attempting to allocate %lu pages (order %u)\n",
                total_pages, max_order);
        
        /* 策略1: 尝试分配大块连续内存（最多尝试到order 10，即4MB） */
        for (i = min(max_order, 10); i >= 0; i--) {
            unsigned int chunk_pages = 1UL << i;
            unsigned int num_chunks_needed = (total_pages + chunk_pages - 1) / chunk_pages;
            
            if (num_chunks_needed > MAX_PAGE_CHUNKS) {
                continue;  /* 块数太多，跳过 */
            }
            
            pr_info("SHM: Trying allocation strategy: order=%d, chunks=%u\n",
                    i, num_chunks_needed);
            
            /* 尝试分配所有块 */
            for (num_chunks = 0; num_chunks < num_chunks_needed; num_chunks++) {
                struct page *page;
                unsigned long flags = GFP_KERNEL | __GFP_ZERO | __GFP_NOWARN;
                
                page = alloc_pages(flags, i);
                if (!page) {
                    /* 分配失败，释放已分配的块 */
                    pr_warn("SHM: Failed to allocate chunk %u (order %d)\n",
                            num_chunks, i);
                    goto cleanup_chunks;
                }
                
                page_chunks[num_chunks].virt_addr = page_to_virt(page);
                page_chunks[num_chunks].phys_addr = page_to_pfn(page) << PAGE_SHIFT;
                page_chunks[num_chunks].order = i;
                page_chunks[num_chunks].num_pages = chunk_pages;
            }
            
            /* 成功分配所有块 */
            virt_base = page_chunks[0].virt_addr;
            phys_base = page_chunks[0].phys_addr;
            pr_info("SHM: Successfully allocated %u chunks (order %d)\n",
                    num_chunks, i);
            break;
            
cleanup_chunks:
            /* 释放已分配的块 */
            while (num_chunks > 0) {
                num_chunks--;
                __free_pages(virt_to_page(page_chunks[num_chunks].virt_addr),
                            page_chunks[num_chunks].order);
            }
        }
        
        /* 策略2: 如果大块分配失败，使用vmalloc（失去物理连续性） */
        if (!virt_base) {
            pr_warn("SHM: Large page allocation failed, falling back to vmalloc\n");
            virt_base = vmalloc(SHM_POOL_SIZE);
            if (!virt_base) {
                pr_err("SHM: vmalloc also failed\n");
                kfree(g_shm_pool->bitmap);
                kfree(g_shm_pool);
                return -ENOMEM;
            }
            phys_base = 0;  /* vmalloc不保证物理连续性 */
            num_chunks = 0;  /* 标记使用vmalloc */
            pr_info("SHM: Using vmalloc for memory pool\n");
        }
        
        g_shm_pool->physical_base = (void *)phys_base;
        
        pr_info("SHM: SMR (Physical Memory) allocated: virt=%p, phys=%lx\n",
                virt_base, phys_base);
    }
    
    /* 分配SVMA（Shared Virtual Memory Area）
     * 使用 SHM_SVMA_ALLOC_SIZE（512MB），避免 vmalloc 过大导致 insmod 报 Cannot allocate memory
     */
    {
        g_shm_pool->svma_size = SHM_SVMA_ALLOC_SIZE;
        g_shm_pool->svma_base = vmalloc(g_shm_pool->svma_size);
        if (!g_shm_pool->svma_base) {
            pr_err("SHM: Failed to allocate SVMA\n");
            /* 清理已分配的物理内存 */
            if (num_chunks > 0) {
                while (num_chunks > 0) {
                    num_chunks--;
                    __free_pages(virt_to_page(page_chunks[num_chunks].virt_addr),
                                page_chunks[num_chunks].order);
                }
            } else {
                vfree(g_shm_pool->physical_base);
            }
            kfree(g_shm_pool->bitmap);
            kfree(g_shm_pool);
            return -ENOMEM;
        }
        
        /* 初始化SVMA bitmap（用于跟踪slot分配） */
        {
            size_t svma_bitmap_size = BITS_TO_LONGS(SHM_MAX_SLOTS) * sizeof(unsigned long);
            g_shm_pool->svma_bitmap = kzalloc(svma_bitmap_size, GFP_KERNEL);
            if (!g_shm_pool->svma_bitmap) {
                pr_err("SHM: Failed to allocate SVMA bitmap\n");
                vfree(g_shm_pool->svma_base);
                if (num_chunks > 0) {
                    while (num_chunks > 0) {
                        num_chunks--;
                        __free_pages(virt_to_page(page_chunks[num_chunks].virt_addr),
                                    page_chunks[num_chunks].order);
                    }
                } else {
                    vfree(g_shm_pool->physical_base);
                }
                kfree(g_shm_pool->bitmap);
                kfree(g_shm_pool);
                return -ENOMEM;
            }
        }
        
        pr_info("SHM: SVMA (Virtual Memory) allocated: base=%p, size=%llu\n",
                g_shm_pool->svma_base, g_shm_pool->svma_size);
    }
    
    /* 初始化锁 */
    spin_lock_init(&g_shm_pool->pool_lock);
    atomic_set(&g_shm_pool->active_slots, 0);
    
    /* 初始化空闲Slot队列 */
    INIT_LIST_HEAD(&g_shm_pool->free_slot_queue);
    
    /* 初始化Token树 */
    g_shm_pool->token_tree = RB_ROOT;
    
    /* 初始化Slot数组 */
    {
        int i;
        for (i = 0; i < SHM_SVMA_NUM_SLOTS; i++) {
            g_shm_pool->slots[i].slot_id = i;
            g_shm_pool->slots[i].seed = 0;
            g_shm_pool->slots[i].base_addr = 0;
            g_shm_pool->slots[i].subslot_size = SHM_DEFAULT_SUBSLOT_SIZE;
            g_shm_pool->slots[i].num_sublots = 0;
            g_shm_pool->slots[i].num_valid_sublots = 0;
            g_shm_pool->slots[i].valid_indices = NULL;
            g_shm_pool->slots[i].valid_bitmap = NULL;
            g_shm_pool->slots[i].token = 0;
            g_shm_pool->slots[i].base_addr = 0;  /* SVMA中的虚拟地址，初始为0 */
            g_shm_pool->slots[i].physical_subslot_base = 0;  /* 物理subslot起始ID，初始为0 */
            g_shm_pool->slots[i].metadata_block = NULL;
            g_shm_pool->slots[i].subslot_bitmap = NULL;
            INIT_LIST_HEAD(&g_shm_pool->slots[i].subslot_list);
            INIT_LIST_HEAD(&g_shm_pool->slots[i].slot_list);
            g_shm_pool->slots[i].process_tree = RB_ROOT;
            init_rwsem(&g_shm_pool->slots[i].lock);
            atomic_set(&g_shm_pool->slots[i].refcount, 0);
            g_shm_pool->slots[i].in_free_queue = false;
        }
    }
    
    pr_info("SHM: Pool initialized: %u subslots, %llu bytes\n",
            num_sublots, (unsigned long long)SHM_POOL_SIZE);
    
    return 0;
}

/**
 * 清理共享内存池
 */
void shm_pool_cleanup(void)
{
    if (!g_shm_pool)
        return;
    
    pr_info("SHM: Cleaning up shared memory pool...\n");
    
    /* 释放SVMA */
    if (g_shm_pool->svma_base) {
        vfree(g_shm_pool->svma_base);
        g_shm_pool->svma_base = NULL;
    }
    
    if (g_shm_pool->svma_bitmap) {
        kfree(g_shm_pool->svma_bitmap);
        g_shm_pool->svma_bitmap = NULL;
    }
    
    /* 释放物理内存（SMR） */
    if (g_shm_pool->physical_base || num_chunks > 0) {
        if (num_chunks > 0) {
            /* 使用alloc_pages分配的，需要释放每个chunk */
            int i;
            for (i = 0; i < num_chunks; i++) {
                __free_pages(virt_to_page(page_chunks[i].virt_addr),
                            page_chunks[i].order);
            }
            num_chunks = 0;
        } else {
            /* 使用vmalloc分配的 */
            if (g_shm_pool->physical_base)
                vfree(g_shm_pool->physical_base);
        }
        g_shm_pool->physical_base = NULL;
    }
    
    /* 释放BitMap */
    if (g_shm_pool->bitmap) {
        kfree(g_shm_pool->bitmap);
    }
    
    /* 释放池结构 */
    kfree(g_shm_pool);
    g_shm_pool = NULL;
    
    pr_info("SHM: Pool cleanup completed\n");
}

/* 注意：alloc_subslot和free_subslot已被alloc_contiguous_sublots和
 * free_contiguous_sublots替代，保留这些函数以备将来使用
 */

/**
 * 分配连续的subslot
 * 返回起始subslot ID，失败返回负数
 */
int alloc_contiguous_sublots(u32 count)
{
    u32 start_id, i;
    unsigned long flags;
    
    if (!g_shm_pool || count == 0)
        return -EINVAL;
    
    if (count > g_shm_pool->num_sublots)
        return -ENOSPC;
    
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    
    /* 查找连续的count个空闲subslot */
    start_id = 0;
    while (start_id + count <= g_shm_pool->num_sublots) {
        /* 检查从start_id开始的count个subslot是否都空闲 */
        bool found = true;
        for (i = 0; i < count; i++) {
            if (test_bit(start_id + i, g_shm_pool->bitmap)) {
                found = false;
                start_id += i + 1;  /* 跳过已分配的subslot */
                break;
            }
        }
        
        if (found) {
            /* 标记为已分配 */
            for (i = 0; i < count; i++) {
                set_bit(start_id + i, g_shm_pool->bitmap);
            }
            spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
            return start_id;
        }
    }
    
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
    return -ENOSPC;
}

/**
 * 释放连续的subslot（内部函数，不获取锁）
 */
static void free_contiguous_sublots_unlocked(u32 start_id, u32 count)
{
    u32 i;
    
    if (!g_shm_pool || start_id + count > g_shm_pool->num_sublots)
        return;
    
    /* 清除BitMap标记 */
    for (i = 0; i < count; i++) {
        clear_bit(start_id + i, g_shm_pool->bitmap);
    }
}

/**
 * 释放连续的subslot（带锁版本）
 */
void free_contiguous_sublots(u32 start_id, u32 count)
{
    unsigned long flags;
    
    if (!g_shm_pool || start_id + count > g_shm_pool->num_sublots)
        return;
    
    spin_lock_irqsave(&g_shm_pool->pool_lock, flags);
    free_contiguous_sublots_unlocked(start_id, count);
    spin_unlock_irqrestore(&g_shm_pool->pool_lock, flags);
}

/**
 * 获取subslot的物理地址（或虚拟地址，如果使用vmalloc）
 * 注意：返回的是SMR中的地址，不是SVMA中的地址
 */
void *get_subslot_physical_addr(u32 subslot_id)
{
    void *base_addr;
    
    if (!g_shm_pool || subslot_id >= g_shm_pool->num_sublots)
        return NULL;
    
    /* 获取SMR的基址（可能是物理地址或虚拟地址） */
    if (num_chunks > 0) {
        /* 使用alloc_pages分配，使用第一个chunk的虚拟地址作为基址 */
        base_addr = page_chunks[0].virt_addr;
    } else {
        /* 使用vmalloc分配 */
        base_addr = g_shm_pool->physical_base;
        if (!base_addr)
            return NULL;
    }
    
    return (char *)base_addr + (subslot_id * SHM_DEFAULT_SUBSLOT_SIZE);
}

/* 导出函数供其他模块使用 */
EXPORT_SYMBOL(shm_pool_init);
EXPORT_SYMBOL(shm_pool_cleanup);
EXPORT_SYMBOL(alloc_contiguous_sublots);
EXPORT_SYMBOL(free_contiguous_sublots);
EXPORT_SYMBOL(get_subslot_physical_addr);


