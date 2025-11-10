# 内核模块实现指南

## 实现顺序建议

根据模块间的依赖关系，建议按以下顺序逐步实现：

### 阶段1: 完善基础内存池 (shm_pool.c)

**优先级**: ⭐⭐⭐⭐⭐ (最高)

**需要完成的工作**:
1. 实现物理内存分配（`shm_pool_init`中的TODO）
2. 实现物理内存释放（`shm_pool_cleanup`中的TODO）
3. 导出 `alloc_subslot()` 和 `free_subslot()` 供其他模块使用

**关键技术点**:
- 使用 `alloc_pages()` 或 `__get_free_pages()` 分配连续物理页
- 考虑使用 `GFP_KERNEL` 或 `GFP_HIGHUSER` 标志
- 对于大块内存（1GB），可能需要分多次分配或使用 `vmalloc()`
- 记录物理地址到虚拟地址的映射关系

**参考代码结构**:
```c
// 在 shm_pool_init() 中
int order = get_order(SHM_POOL_SIZE);  // 计算需要的页阶数
struct page *pages = alloc_pages(GFP_KERNEL | __GFP_ZERO, order);
if (!pages) {
    // 降级策略：分块分配
    // ...
}
g_shm_pool->physical_base = page_to_virt(pages);
```

**注意事项**:
- 1GB连续物理内存可能分配失败，需要实现降级策略
- 考虑使用 `vmalloc()` 作为备选方案（但会失去物理连续性）
- 记录分配的页，以便清理时正确释放

---

### 阶段2: 实现基础分配器 (shm_allocator.c)

**优先级**: ⭐⭐⭐⭐⭐ (最高)

**需要完成的工作**:
1. 实现 `shm_alloc()` - 根据大小分配subslot
2. 实现 `shm_free()` - 释放分配的subslot
3. 实现 `shm_get_address()` - 返回虚拟地址（暂不随机化）

**关键技术点**:
- 计算所需subslot数量：`num_sublots = (size + SHM_SUBSLOT_SIZE - 1) / SHM_SUBSLOT_SIZE`
- 调用 `alloc_subslot()` 分配连续的subslot
- 创建 `shm_slot` 结构并初始化
- 创建 `shm_subslot` 结构并加入slot的链表
- 实现handle编码：可以将slot_id编码到handle中

**Handle编码建议**:
```c
// handle格式: [slot_id:32][subslot_offset:32]
shm_handle_t handle = ((u64)slot_id << 32) | subslot_base_id;
```

**快速路径优化**:
- 使用per-CPU缓存减少锁竞争
- 小分配（< 4KB）直接返回单个subslot
- 预分配slot结构，避免动态分配

**性能目标**: < 300 CPU cycles

**测试要点**:
- 测试不同大小的分配（4KB到1GB）
- 测试并发分配/释放
- 使用 `rdtsc` 测量实际cycle数

---

### 阶段3: 实现地址随机化 (shm_mapping.c)

**优先级**: ⭐⭐⭐⭐

**需要完成的工作**:
1. 实现seed生成函数
2. 实现地址映射函数（将物理地址映射到随机虚拟地址）
3. 实现地址验证函数
4. 实现稀疏分布策略

**关键技术点**:
- 使用 `get_random_bytes()` 生成随机seed
- 地址映射算法：`virtual_addr = base + (physical_addr * seed) % range`
- 稀疏分布：确保地址间距满足稀疏度目标（10^-5）
- 使用红黑树或哈希表存储地址映射关系

**地址映射函数示例**:
```c
u64 shm_map_address(u64 physical_addr, u64 seed, u64 base, u64 range)
{
    // 使用哈希函数实现随机化
    u64 hash = physical_addr * seed;
    hash = hash ^ (hash >> 32);
    return base + (hash % range);
}
```

**稀疏度检查**:
- 计算相邻地址的最小间距
- 确保间距满足：`min_spacing / total_range >= SHM_SPARSITY_TARGET`

**集成到分配器**:
- 在 `shm_alloc()` 中调用映射函数
- 在 `shm_get_address()` 中使用随机化地址

---

### 阶段4: 实现访问权限控制 (shm_access_control.c)

**优先级**: ⭐⭐⭐⭐

**需要完成的工作**:
1. 实现进程-Slot权限映射（使用红黑树）
2. 实现seed分发机制
3. 实现权限检查函数
4. 实现 `shm_grant_access()` - 授予其他进程访问权限

**关键技术点**:
- 使用 `struct shm_process_access` 存储权限信息
- 使用红黑树（`struct rb_root`）管理进程权限
- 每个进程对每个slot有独立的seed
- 权限检查在 `shm_get_address()` 中进行

**红黑树操作**:
```c
// 查找进程权限
struct shm_process_access *find_access(u32 slot_id, pid_t pid)
{
    struct shm_slot *slot = &g_shm_pool->slots[slot_id];
    struct rb_node *node = slot->process_tree.rb_node;
    // ... 遍历查找
}

// 插入权限
int insert_access(u32 slot_id, pid_t pid, u64 seed)
{
    // 创建 shm_process_access 结构
    // 插入到红黑树
}
```

**Seed分发**:
- 主进程分配时，自动获得seed
- 通过 `shm_grant_access()` 时，生成新的seed给目标进程
- Seed用于地址映射，确保不同进程看到不同的虚拟地址

**权限检查流程**:
1. 从handle解码slot_id
2. 查找当前进程（`current->pid`）的权限
3. 如果无权限，返回错误
4. 如果有权限，使用进程的seed计算地址

---

### 阶段5: 实现隔离保护机制 (shm_isolation-main.c 扩展)

**优先级**: ⭐⭐⭐

**需要完成的工作**:
1. 实现RedZone设置
2. 实现页表权限管理
3. 实现异常处理（页错误处理）
4. 集成到模块初始化

**关键技术点**:
- RedZone: 在每个slot边界设置不可访问页
- 页表操作: 使用 `set_memory_ro()`, `set_memory_nx()` 等
- 页错误处理: 注册页错误处理函数，检查是否为越界访问

**RedZone设置**:
```c
// 在分配slot后，设置RedZone页为不可访问
int setup_redzone(struct shm_slot *slot)
{
    void *redzone_start = slot->base_addr + slot->size;
    // 使用 set_memory_ro() 或直接修改页表
    // 标记为不可访问
}
```

**页表权限管理**:
- 正常区域: 可读写
- RedZone: 不可访问（触发页错误）
- 使用 `set_memory_*` 系列函数或直接操作页表

**异常处理**:
- 注册页错误处理函数
- 检查访问地址是否在RedZone中
- 如果是，记录错误并终止进程或返回错误

---

## 实现技巧和注意事项

### 1. 内存管理
- **物理内存分配**: 大块连续内存可能失败，需要降级策略
- **虚拟内存映射**: 考虑使用 `vmalloc()` 作为备选
- **内存对齐**: 确保subslot对齐到4KB边界

### 2. 并发控制
- **锁粒度**: 使用细粒度锁（per-slot锁）减少竞争
- **无锁优化**: 对于只读操作，考虑使用RCU
- **死锁避免**: 注意锁的获取顺序

### 3. 性能优化
- **快速路径**: 小分配使用快速路径，避免复杂计算
- **缓存友好**: 使用per-CPU缓存
- **预分配**: 预分配常用结构，减少动态分配

### 4. 错误处理
- **资源清理**: 确保所有错误路径都正确清理资源
- **错误码**: 使用标准的Linux错误码（-ENOMEM, -EINVAL等）
- **日志记录**: 使用 `pr_info()`, `pr_err()` 记录关键操作

### 5. 调试建议
- **分步实现**: 每完成一个阶段就测试
- **使用dmesg**: 查看内核日志输出
- **单元测试**: 为每个函数编写测试用例
- **性能分析**: 使用 `rdtsc` 测量关键路径的cycle数

### 6. 安全考虑
- **输入验证**: 验证所有用户输入（size, handle等）
- **边界检查**: 防止数组越界
- **权限检查**: 确保权限检查在关键路径上

---

## 测试策略

### 单元测试
1. **shm_pool**: 测试subslot分配/释放
2. **shm_allocator**: 测试不同大小的分配
3. **shm_mapping**: 测试地址随机化正确性
4. **shm_access_control**: 测试权限授予和检查

### 集成测试
1. 完整分配流程
2. 多进程并发访问
3. 权限隔离验证
4. RedZone越界检测

### 性能测试
1. 分配/释放延迟（目标: < 300 cycles）
2. 访问延迟（目标: ≤ 5% overhead）
3. 并发性能

---

## 参考资源

### Linux内核API
- `alloc_pages()` / `__get_free_pages()` - 物理页分配
- `vmalloc()` / `vfree()` - 虚拟内存分配
- `get_random_bytes()` - 随机数生成
- `set_memory_ro()` / `set_memory_nx()` - 页表权限
- `current->pid` - 当前进程ID

### 数据结构
- `struct list_head` - 双向链表
- `struct rb_root` / `struct rb_node` - 红黑树
- `spinlock_t` / `rw_semaphore` - 锁机制

### 调试工具
- `dmesg` - 查看内核日志
- `pr_info()` / `pr_err()` - 内核打印
- `rdtsc` - CPU cycle计数

---

## 下一步行动

1. **立即开始**: 完善 `shm_pool.c` 的物理内存分配
2. **实现分配器**: 实现基础的 `shm_alloc()` 和 `shm_free()`
3. **逐步集成**: 每完成一个模块就集成测试
4. **性能调优**: 在功能正确后，进行性能优化

祝实现顺利！🚀

