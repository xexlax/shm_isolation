# SVMA集成实现总结

## 实现概述

已成功引入SVMA（Shared Virtual Memory Area）概念，并将地址映射模块与分配器结合，实现了完整的虚拟地址空间管理。

## SVMA架构

### 内存层次结构

```
SVMA (Shared Virtual Memory Area)
├── Slot 0 (虚拟地址空间)
│   ├── Subslot 0 (虚拟地址)
│   ├── Subslot 1 (虚拟地址)
│   └── ...
├── Slot 1 (虚拟地址空间)
│   ├── Subslot 0 (虚拟地址)
│   └── ...
└── ...

SMR (Shared Memory Region) - 物理内存
├── Subslot 0 (物理地址)
├── Subslot 1 (物理地址)
└── ...

映射关系：SMR中的物理subslot → SVMA中slot的合法subslot位置
```

### 关键概念

1. **SMR (Shared Memory Region)**: 连续的物理内存池
   - 大小：1GB
   - 使用 `alloc_pages()` 或 `vmalloc()` 分配
   - 存储在 `g_shm_pool->physical_base`

2. **SVMA (Shared Virtual Memory Area)**: 虚拟地址空间
   - 大小：`SHM_MAX_SLOTS * SHM_DEFAULT_SLOT_SUBSLOTS * SHM_DEFAULT_SUBSLOT_SIZE`
   - 使用 `vmalloc()` 分配（不需要物理连续性）
   - 存储在 `g_shm_pool->svma_base`
   - 包含所有slot的虚拟地址空间

3. **Slot**: SVMA中的虚拟地址段
   - 每个slot在SVMA中占据固定大小的虚拟地址空间
   - `slot->base_addr` 是slot在SVMA中的虚拟地址
   - `slot->physical_subslot_base` 是物理subslot起始ID

4. **Subslot**: Slot中的虚拟地址单元
   - 每个subslot在slot中占据固定大小的虚拟地址
   - 通过 `shm_get_subslot_addr()` 返回SVMA中的虚拟地址

## 数据结构修改

### `struct shm_pool`

```c
struct shm_pool {
    void *physical_base;      /* SMR基地址（物理内存） */
    void *svma_base;          /* SVMA基地址（虚拟内存） */
    u64 pool_size;            /* SMR大小 */
    u64 svma_size;            /* SVMA大小 */
    unsigned long *svma_bitmap; /* SVMA中slot分配状态 */
    // ... 其他字段
};
```

### `struct shm_slot`

```c
struct shm_slot {
    u64 base_addr;              /* SVMA中的虚拟地址 */
    u32 physical_subslot_base;  /* 物理subslot起始ID（SMR中） */
    // ... 其他字段
};
```

## 核心流程

### 1. 模块初始化

```c
shm_pool_init()
├── 分配SMR（物理内存池）
│   └── 1GB连续物理内存
├── 分配SVMA（虚拟内存区域）
│   └── 所有slot的虚拟地址空间
└── 初始化SVMA bitmap
```

### 2. Slot申请流程

```c
shm_request_slot(token, subslot_size)
├── 从SMR分配物理subslot
│   └── alloc_contiguous_sublots(num_sublots)
├── 在SVMA中为slot分配虚拟地址空间
│   └── shm_alloc_slot_svma(slot_id)
│       └── slot->base_addr = SVMA中的虚拟地址
├── 将物理subslot映射到SVMA中的slot位置
│   └── for each subslot:
│       └── shm_map_physical_to_virtual(phys_addr, seed, slot_id)
│           └── 映射到slot的合法subslot位置
└── 生成合法subslot索引
    └── generate_valid_indices()
```

### 3. Subslot访问流程

```c
shm_get_subslot_addr(sbase, sseed, idx)
├── 查找slot（通过sbase/sseed）
├── 验证idx合法性（valid_bitmap）
└── 返回SVMA中的虚拟地址
    └── slot->base_addr + idx * subslot_size
```

### 4. Slot释放流程

```c
shm_release_slot(sbase, sseed)
├── 清理地址映射
│   └── for each subslot:
│       └── shm_unmap_physical(phys_addr)
├── 释放SVMA中的slot虚拟地址空间
│   └── shm_free_slot_svma(slot_id)
├── 释放物理subslot
│   └── free_contiguous_sublots(subslot_base, num_sublots)
└── 清理slot状态
```

## 地址映射机制

### 物理地址到虚拟地址映射

**函数**: `shm_map_physical_to_virtual(physical_addr, seed, target_slot_id)`

**流程**:
1. 验证物理地址在SMR范围内
2. 如果 `target_slot_id == UINT_MAX`，随机选择slot；否则使用指定slot
3. 在目标slot中查找合法subslot
4. 计算SVMA中的虚拟地址：
   ```
   virt_addr = slot_svma_base + subslot_idx * subslot_size + random_offset
   ```
5. 建立双向映射关系（物理→虚拟，虚拟→物理）

### 虚拟地址计算

**Slot在SVMA中的基址**:
```c
slot_svma_base = svma_base + slot_id * slot_size
slot_size = SHM_DEFAULT_SLOT_SUBSLOTS * SHM_DEFAULT_SUBSLOT_SIZE
```

**Subslot在SVMA中的地址**:
```c
subslot_virt_addr = slot_svma_base + subslot_idx * subslot_size + random_offset
```

## 关键函数

### SVMA管理

- `shm_alloc_slot_svma(slot_id)`: 在SVMA中为slot分配虚拟地址空间
- `shm_free_slot_svma(slot_id)`: 释放SVMA中slot的虚拟地址空间

### 地址映射

- `shm_map_physical_to_virtual(phys_addr, seed, target_slot_id)`: 映射物理地址到SVMA
- `shm_map_virtual_to_physical(virt_addr)`: 反向查找物理地址
- `shm_unmap_physical(phys_addr)`: 移除映射

## 安全性特性

1. **地址随机化**: 物理地址映射到SVMA中的随机位置
2. **稀疏分布**: 在subslot内添加随机偏移
3. **合法性验证**: 只映射到合法subslot
4. **双向映射**: 支持虚拟地址到物理地址的反向查找

## 性能特性

1. **O(1)访问**: Subslot访问直接计算SVMA地址
2. **O(log n)映射查找**: 使用红黑树实现映射查找
3. **内存开销**: SVMA大小 = 1024 slots * 20 subslots * 2MB ≈ 40GB虚拟地址空间

## 测试建议

1. **基本功能测试**:
   - 测试slot申请和释放
   - 测试subslot访问
   - 验证地址映射正确性

2. **地址映射测试**:
   - 验证物理地址正确映射到SVMA
   - 验证反向查找正确性
   - 测试映射清理

3. **性能测试**:
   - 测量subslot访问延迟
   - 测试映射查找性能

---

**实现日期**: 2024-11-10  
**状态**: ✅ 已实现并编译通过

