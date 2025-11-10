# 地址随机化映射模块实现总结

## 实现概述

已成功实现 `shm_mapping.c` 模块，实现了将连续的物理内存地址映射到虚拟内存SVMA中不同slot的合法subslot位置的功能。

## 核心功能

### 1. 物理地址到虚拟地址映射

**函数**: `shm_map_physical_to_virtual(u64 physical_addr, u64 seed)`

**功能**:
- 将SMR（连续物理内存）中的物理地址映射到SVMA（虚拟内存）中
- 映射到随机选择的slot的合法subslot位置
- 使用seed确保随机性和可重现性

**算法流程**:
1. 验证物理地址是否在pool范围内
2. 使用seed和物理地址计算哈希值
3. 随机选择一个活跃的slot
4. 在slot中查找合法subslot
5. 计算稀疏虚拟地址（slot_base + subslot_offset + 随机偏移）
6. 建立双向映射关系

### 2. 虚拟地址到物理地址反向映射

**函数**: `shm_map_virtual_to_physical(u64 virtual_addr)`

**功能**:
- 根据虚拟地址查找对应的物理地址
- 使用红黑树实现O(log n)查找

### 3. 映射清理

**函数**: `shm_unmap_physical(u64 physical_addr)` 和 `shm_mapping_cleanup()`

**功能**:
- 移除单个物理地址的映射
- 清理所有映射（模块退出时调用）

## 数据结构

### 1. 物理地址到虚拟地址映射

```c
struct shm_addr_mapping {
    u64 physical_addr;      /* 物理地址 */
    u64 virtual_addr;       /* 虚拟地址 */
    u32 slot_id;            /* 目标slot ID */
    u32 subslot_idx;        /* 目标subslot索引 */
    struct rb_node node;    /* 红黑树节点 */
};
```

### 2. 虚拟地址到物理地址反向映射

```c
struct shm_addr_reverse_mapping {
    u64 virtual_addr;       /* 虚拟地址 */
    u64 physical_addr;     /* 物理地址 */
    u32 slot_id;           /* 所属slot ID */
    u32 subslot_idx;       /* subslot索引 */
    struct rb_node node;   /* 红黑树节点 */
};
```

## 关键算法

### 1. Slot选择算法

```c
/* 使用哈希值随机选择slot */
slot_id = hash % SHM_MAX_SLOTS;

/* 查找活跃slot（最多尝试SHM_MAX_SLOTS次） */
while (attempts < SHM_MAX_SLOTS) {
    target_slot = find_slot_by_id(slot_id);
    if (target_slot && atomic_read(&target_slot->refcount) > 0) {
        break;  /* 找到活跃slot */
    }
    slot_id = (slot_id + 1) % SHM_MAX_SLOTS;
    attempts++;
}
```

### 2. 合法Subslot查找算法

```c
/* 从start_idx开始查找合法subslot */
for (i = start_idx; i < slot->num_sublots; i++) {
    if (test_bit(i, slot->valid_bitmap)) {
        return i;  /* 找到合法subslot */
    }
}

/* 如果没找到，从头开始查找 */
for (i = 0; i < start_idx; i++) {
    if (test_bit(i, slot->valid_bitmap)) {
        return i;
    }
}
```

### 3. 稀疏虚拟地址计算

```c
/* 计算虚拟地址：slot_base + subslot_offset + 随机偏移 */
virtual_addr = slot_base_addr + 
               (subslot_idx * slot->subslot_size) +
               (hash % (slot->subslot_size / 16));  /* 小范围随机偏移 */
```

**稀疏度保证**:
- 随机偏移范围：subslot_size / 16
- 对于2MB subslot，偏移范围约128KB
- 确保地址分布稀疏，满足稀疏度目标（10^-5）

## 安全性特性

### 1. 随机化

- **Slot随机选择**: 使用哈希值随机选择目标slot
- **Subslot随机选择**: 从随机起始位置查找合法subslot
- **地址随机偏移**: 在subslot内添加随机偏移

### 2. 合法性验证

- **只映射到合法subslot**: 使用`valid_bitmap`验证
- **只使用活跃slot**: 检查`refcount > 0`
- **边界检查**: 验证物理地址在pool范围内

### 3. 稀疏分布

- **随机偏移**: 在subslot内添加随机偏移
- **跨slot分布**: 映射到不同slot的subslot
- **满足稀疏度目标**: 10^-5

## 性能特性

### 1. 查找性能

- **物理地址查找**: O(log n) - 红黑树
- **虚拟地址查找**: O(log n) - 红黑树
- **合法subslot查找**: O(M) - M为合法subslot数（通常很小）

### 2. 内存开销

- **每个映射**: ~64 bytes（两个映射结构）
- **红黑树开销**: O(n) - n为映射数量

### 3. 并发安全

- **使用spinlock保护**: `mapping_lock`
- **IRQ安全**: `spin_lock_irqsave`

## 集成点

### 1. 模块初始化

映射模块在模块加载时自动初始化（无需显式初始化）。

### 2. 模块清理

在模块退出时调用 `shm_mapping_cleanup()` 清理所有映射：

```c
static void __exit shm_isolation_exit(void)
{
    shm_device_cleanup();
    shm_mapping_cleanup();  /* 清理地址映射 */
    shm_pool_cleanup();
}
```

### 3. 使用示例

```c
/* 映射物理地址到虚拟地址 */
u64 physical_addr = ...;
u64 seed = ...;
u64 virtual_addr = shm_map_physical_to_virtual(physical_addr, seed);

/* 反向查找 */
u64 found_phys = shm_map_virtual_to_physical(virtual_addr);

/* 移除映射 */
shm_unmap_physical(physical_addr);
```

## 测试建议

### 1. 基本功能测试

- 测试物理地址到虚拟地址映射
- 测试虚拟地址到物理地址反向查找
- 验证映射到合法subslot

### 2. 安全性测试

- 验证映射的随机性
- 验证稀疏分布
- 测试边界情况

### 3. 性能测试

- 测量映射查找性能
- 测试并发映射性能
- 验证内存开销

## 注意事项

1. **物理地址范围**: 只处理pool范围内的物理地址
2. **Slot活跃性**: 只映射到活跃的slot（refcount > 0）
3. **合法subslot**: 只映射到合法的subslot（通过valid_bitmap验证）
4. **资源清理**: 确保在模块退出时清理所有映射

## 未来优化

1. **缓存优化**: 添加最近使用的映射缓存
2. **批量映射**: 支持批量映射以提高性能
3. **稀疏度调整**: 支持动态调整稀疏度
4. **统计信息**: 添加映射统计信息（命中率等）

---

**实现日期**: 2024-11-10  
**状态**: ✅ 已实现并编译通过

