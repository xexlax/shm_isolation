#ifndef _SHM_CORE_H
#define _SHM_CORE_H

#include <linux/types.h>
#include <linux/spinlock.h>
#include <linux/rwsem.h>
#include <linux/list.h>
#include <linux/rbtree.h>
#include <linux/mm.h>

/* 配置参数 */
#define SHM_DEFAULT_SUBSLOT_SIZE (2 * 1024 * 1024)  /* 默认2MB subslot大小 */
#define SHM_DEFAULT_SLOT_SUBSLOTS 20                 /* 默认每个Slot包含的subslot数量（总） */
#define SHM_VALID_SUBSLOTS_RATIO 0.2                 /* 合法subslot比例：20% */
#define SHM_VALID_SUBSLOTS_MIN 2                     /* 最少合法subslot数 */
#define SHM_POOL_SIZE           (1024 * 1024 * 1024)  /* 1GB 共享内存池（SMR） */
#define SHM_SVMA_SIZE          (SHM_MAX_SLOTS * SHM_DEFAULT_SLOT_SUBSLOTS * SHM_DEFAULT_SUBSLOT_SIZE)  /* 逻辑 SVMA 大小（仅用于文档） */
/* 实际 vmalloc 分配大小，避免 insmod 报 Cannot allocate memory（40GB 过大） */
#define SHM_SVMA_ALLOC_SIZE     (512ULL * 1024 * 1024)   /* 512MB */
#define SHM_SVMA_NUM_SLOTS      ((u32)(SHM_SVMA_ALLOC_SIZE / (SHM_DEFAULT_SLOT_SUBSLOTS * SHM_DEFAULT_SUBSLOT_SIZE)))  /* 约 12 个 slot */
#define SHM_MAX_SLOTS           1024            /* 最大 Slot 数量（数组维度）；实际可用为 SHM_SVMA_NUM_SLOTS */
#define SHM_REDZONE_SIZE        (2 * 1024)      /* 2KB RedZone大小 */
#define SHM_SPARSITY_TARGET     1e-5            /* 稀疏度目标：10^-5 */
#define SHM_MAX_TOKEN_SIZE      64              /* Token最大长度 */

/* Token类型 */
typedef u64 shm_token_t;

/* 共享内存句柄（兼容旧接口） */
typedef u64 shm_handle_t;

/* 兼容旧定义 */
#define SHM_SUBSLOT_SIZE  SHM_DEFAULT_SUBSLOT_SIZE

/* Slot信息结构（返回给用户态） */
struct shm_slot_info {
    u64 sbase;          /* Slot基础地址 */
    u64 sseed;          /* Slot随机化种子 */
    u32 idx;            /* Slot索引 */
    u32 subslot_size;   /* Sub-slot大小 */
    u32 num_sublots;    /* Sub-slot数量 */
};

/* Slot区域结构 */
struct shm_slot {
    u32 slot_id;                    /* Slot ID */
    u64 seed;                        /* 随机化种子（SSeed） */
    u64 base_addr;                   /* 基础地址（SBase）- SVMA中的虚拟地址 */
    u32 physical_subslot_base;       /* 物理subslot起始ID（SMR中） */
    u32 subslot_size;                /* Sub-slot大小（可配置） */
    u32 num_sublots;                 /* Sub-slot总数量（N） */
    u32 num_valid_sublots;           /* 合法Sub-slot数量（M） */
    u32 *valid_indices;              /* 合法索引数组（M个，动态分配） */
    unsigned long *valid_bitmap;     /* 合法索引位图（快速验证，动态分配） */
    shm_token_t token;               /* Token标识 */
    void *metadata_block;            /* 元数据块指针（第0个sub-slot） */
    unsigned long *subslot_bitmap;   /* Sub-slot使用bitmap（在元数据块中） */
    struct list_head subslot_list;   /* 分配的subslot列表 */
    struct list_head slot_list;      /* Slot队列（用于扩展） */
    struct rb_root process_tree;     /* 拥有访问权限的进程树 */
    struct rw_semaphore lock;        /* 读写锁 */
    atomic_t refcount;               /* 引用计数 */
    bool in_free_queue;              /* 是否在空闲队列中 */
};

/* Subslot结构 */
struct shm_subslot {
    u32 subslot_id;                 /* Subslot ID */
    u64 physical_addr;              /* 物理地址 */
    u64 virtual_addr;                /* 虚拟地址（随机化后） */
    struct list_head list;          /* 链表节点 */
    u32 slot_id;                    /* 所属Slot ID */
    atomic_t refcount;              /* 引用计数 */
};

/* 进程访问权限结构 */
struct shm_process_access {
    pid_t pid;                      /* 进程ID */
    u32 slot_id;                    /* Slot ID */
    u64 seed;                       /* 访问种子 */
    struct rb_node node;            /* 红黑树节点 */
};

/* 共享内存池结构 */
struct shm_pool {
    void *physical_base;            /* 物理内存基地址（SMR） */
    void *svma_base;                 /* SVMA基地址（虚拟内存区域） */
    u64 pool_size;                   /* SMR大小（物理内存池） */
    u64 svma_size;                   /* SVMA大小（虚拟内存区域） */
    u32 num_sublots;                 /* subslot数量（基于默认大小） */
    unsigned long *bitmap;           /* BitMap：subslot分配状态（物理内存） */
    unsigned long *svma_bitmap;      /* BitMap：SVMA中slot分配状态 */
    struct shm_slot slots[SHM_MAX_SLOTS];  /* Slot数组 */
    struct list_head free_slot_queue; /* 空闲Slot队列（重随机化后） */
    struct rb_root token_tree;       /* Token到Slot的映射树 */
    spinlock_t pool_lock;            /* 池锁 */
    atomic_t active_slots;           /* 活跃Slot数量 */
};

/* 全局共享内存池实例 */
extern struct shm_pool *g_shm_pool;

/* Token到Slot映射结构 */
struct shm_token_slot {
    shm_token_t token;
    u32 slot_id;
    struct rb_node node;
};

/* 函数声明 */
/* 内存池管理 */
int shm_pool_init(void);
void shm_pool_cleanup(void);
int alloc_contiguous_sublots(u32 count);
void free_contiguous_sublots(u32 start_id, u32 count);
void *get_subslot_physical_addr(u32 subslot_id);

/* 新API接口 */
/* Slot申请：通过token申请Slot，返回SBase, SSeed, Idx */
int shm_request_slot(shm_token_t token, u32 subslot_size, 
                     struct shm_slot_info *info);

/* Sub-slot访问：Func(SBase, SSeed, Idx)获取第idx个sub-slot地址 */
void *shm_get_subslot_addr(u64 sbase, u64 sseed, u32 idx);

/* Sub-slot释放：Lazy模式，在bitmap中标记释放 */
int shm_release_subslot(u64 sbase, u64 sseed, u32 idx);

/* Slot释放：直接回收整个slot，重随机化后加入空闲队列 */
int shm_release_slot(u64 sbase, u64 sseed);

/* Slot扩展：当一个slot用完时，申请下一个slot */
int shm_extend_slot(u64 sbase, u64 sseed, struct shm_slot_info *new_info);

/* 地址映射接口 */
u64 shm_map_physical_to_virtual(u64 physical_addr, u64 seed, u32 target_slot_id);
u64 shm_map_physical_to_virtual_at(u64 physical_addr, u64 seed, u32 slot_id, u32 subslot_idx);
u64 shm_map_virtual_to_physical(u64 virtual_addr);
void shm_unmap_physical(u64 physical_addr);
void shm_mapping_cleanup(void);
/* SVMA管理接口 */
u64 shm_alloc_slot_svma(u32 slot_id);
void shm_free_slot_svma(u32 slot_id);
/* 访问权限管理接口 */
int shm_register_seed(u64 sbase, u64 sseed, pid_t pid);
int shm_unregister_seed(u64 sbase, u64 sseed, pid_t pid);
u64 shm_check_access(u64 sbase, u64 sseed, pid_t pid);
void shm_cleanup_slot_access(struct shm_slot *slot);

/* mmap / 缺页与 RedZone（shm_fault.c） */
struct shm_mmap_ctx {
	u32 slot_id;
};
int shm_mmap_slot_ctx(struct shm_mmap_ctx *ctx, u32 slot_id);
unsigned long shm_slot_mmap_size(void);
const struct vm_operations_struct *shm_get_vm_ops(void);

/* 兼容旧接口（保留） */
shm_handle_t shm_alloc(u64 size, pid_t pid);
int shm_free(shm_handle_t handle, pid_t pid);
void *shm_get_address(shm_handle_t handle, pid_t pid);
int shm_grant_access(shm_handle_t handle, pid_t from_pid, pid_t to_pid);

#endif /* _SHM_CORE_H */


