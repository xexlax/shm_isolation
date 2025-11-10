# 内存分配器设计文档

## 设计概述

本实现借鉴了 **jemalloc** 和 **tcmalloc** 的设计思想，实现了多级内存分配策略，针对高性能细粒度共享内存场景进行了优化。

## 核心设计理念

### 1. 多级分配策略

借鉴 jemalloc/tcmalloc 的 size class 思想，根据分配大小采用不同策略：

- **小对象（≤4KB）**: 快速路径，直接使用单个subslot
- **中对象（4KB-1MB）**: 使用连续subslot分配
- **大对象（>1MB）**: 使用连续subslot分配，但需要更多计算

### 2. 快速路径优化

**目标**: < 300 CPU cycles

**优化策略**:
- 小分配（≤4KB）直接返回单个subslot，避免复杂计算
- 使用atomic操作减少锁竞争
- Handle编码简单高效：`[slot_id:32][subslot_base:32]`

### 3. Handle编码机制

```
Handle格式: [slot_id:32 bits][subslot_base:32 bits]
```

**优点**:
- 编码/解码开销极小（位操作）
- 包含足够信息定位内存位置
- 64位handle可以支持大量slot和subslot

## 实现细节

### shm_pool.c - 内存池管理

#### 物理内存分配策略

1. **策略1: 大块连续分配**
   - 尝试从大到小分配连续物理页（order 10到0）
   - 最多分配256块，每块最大4MB
   - 使用 `alloc_pages()` 分配

2. **策略2: vmalloc降级**
   - 如果连续物理页分配失败，使用 `vmalloc()`
   - 失去物理连续性，但保证功能可用

#### 关键函数

- `alloc_contiguous_sublots(count)`: 分配连续的count个subslot
- `free_contiguous_sublots(start_id, count)`: 释放连续的subslot
- `get_subslot_physical_addr(subslot_id)`: 获取subslot的物理地址

### shm_allocator.c - 多级分配器

#### 分配流程

```
shm_alloc(size, pid)
├─ 计算需要的subslot数量
├─ 快速路径判断（size ≤ 4KB && num_sublots == 1）
│  ├─ 分配单个subslot
│  ├─ 查找空闲slot
│  └─ 初始化slot结构
└─ 慢速路径（大分配）
   ├─ 分配连续subslot
   ├─ 查找空闲slot
   └─ 初始化slot结构
```

#### 数据结构管理

1. **Slot管理**
   - 每个slot对应一个分配的内存区域
   - 使用引用计数管理生命周期
   - 包含subslot链表和进程权限树

2. **Subslot管理**
   - 每个subslot对应4KB内存
   - 记录物理地址和虚拟地址（暂未随机化）
   - 使用链表组织

#### 关键函数

- `shm_alloc(size, pid)`: 分配共享内存
- `shm_free(handle, pid)`: 释放共享内存
- `shm_get_address(handle, pid)`: 获取虚拟地址

## 性能优化技术

### 1. 快速路径优化

```c
// 快速路径：小分配直接返回
if (size <= FAST_PATH_SIZE_THRESHOLD && num_sublots == 1) {
    // 最小化计算开销
    subslot_base = alloc_contiguous_sublots(1);
    slot_id = find_free_slot();
    init_slot(slot_id, subslot_base, 1, pid);
    return MAKE_HANDLE(slot_id, subslot_base);
}
```

### 2. Atomic操作

- 使用 `atomic_t` 管理引用计数
- 减少锁竞争，提高并发性能

### 3. Handle编码优化

```c
// 编码：O(1)操作
handle = ((u64)slot_id << 32) | subslot_base;

// 解码：O(1)操作
slot_id = (u32)(handle >> 32);
subslot_base = (u32)(handle & 0xFFFFFFFF);
```

## 与jemalloc/tcmalloc的对比

| 特性 | jemalloc/tcmalloc | 本实现 |
|------|------------------|--------|
| Size Class | 多级size class | 基于subslot的简化版本 |
| 线程本地缓存 | per-thread cache | 暂未实现（可扩展） |
| 快速路径 | 小对象快速分配 | 小分配（≤4KB）快速路径 |
| 内存对齐 | 缓存行对齐 | 4KB对齐（subslot大小） |
| 碎片管理 | 复杂算法 | BitMap管理 |

## 未来优化方向

### 1. Per-CPU缓存
- 为小分配实现per-CPU缓存
- 减少全局锁竞争

### 2. 预分配优化
- 预分配slot结构
- 预分配常用大小的subslot

### 3. 内存对齐优化
- 确保subslot对齐到缓存行边界
- 提高缓存命中率

### 4. 批量分配
- 对于大分配，考虑批量预分配
- 减少分配次数

## 测试建议

### 性能测试
1. 使用RDTSC测量分配/释放cycle数
2. 验证快速路径性能（目标: < 300 cycles）
3. 并发性能测试

### 功能测试
1. 不同大小分配测试（4KB到1GB）
2. 并发分配/释放测试
3. 内存泄漏检测

## 参考资源

- **jemalloc**: https://github.com/jemalloc/jemalloc
- **tcmalloc**: https://github.com/google/tcmalloc
- **Linux内核内存管理**: 《Understanding the Linux Kernel》

---

**实现日期**: 2024-11-10  
**版本**: v1.0

