# 共享内存API文档

根据 `api.txt` 的功能需求实现的接口函数。

## 核心数据结构

### Slot信息结构
```c
struct shm_slot_info {
    u64 sbase;          /* Slot基础地址 */
    u64 sseed;          /* Slot随机化种子 */
    u32 idx;            /* Slot索引 */
    u32 subslot_size;   /* Sub-slot大小 */
    u32 num_sublots;    /* Sub-slot数量 */
};
```

## API接口函数

### 1. Slot申请接口

```c
int shm_request_slot(shm_token_t token, u32 subslot_size, 
                     struct shm_slot_info *info);
```

**功能**: 通过token申请Memory Slot，内核提前完成Slot初始化

**参数**:
- `token`: Token标识（u64类型）
- `subslot_size`: Sub-slot大小（字节），0表示使用默认大小（2MB）
- `info`: 输出参数，返回Slot信息

**返回值**:
- `0`: 成功
- `-EINVAL`: 参数无效
- `-ENOSPC`: 无可用Slot
- `-EEXIST`: Token已存在（返回已有Slot信息）

**说明**:
- 如果token已存在，返回已有Slot的信息
- 如果subslot_size为0，使用默认大小（2MB）
- 内核自动初始化Slot，包括：
  - 分配subslot内存
  - 生成随机seed
  - 初始化元数据块（第0个sub-slot）
  - 设置bitmap

**示例**:
```c
struct shm_slot_info info;
shm_token_t token = 0x1234567890ABCDEF;
int ret = shm_request_slot(token, 0, &info);  // 使用默认大小
if (ret == 0) {
    printf("Slot: sbase=%llx, sseed=%llx, idx=%u\n",
           info.sbase, info.sseed, info.idx);
}
```

---

### 2. Sub-slot访问接口

```c
void *shm_get_subslot_addr(u64 sbase, u64 sseed, u32 idx);
```

**功能**: 获取第idx个sub-slot的地址

**参数**:
- `sbase`: Slot基础地址
- `sseed`: Slot随机化种子
- `idx`: Sub-slot索引（0为元数据块）

**返回值**:
- 成功: 返回sub-slot的虚拟地址
- 失败: 返回NULL

**说明**:
- `idx=0` 返回元数据块地址
- `idx>0` 返回对应sub-slot地址
- 如果sub-slot未分配（bitmap中未标记），返回NULL

**示例**:
```c
void *addr0 = shm_get_subslot_addr(info.sbase, info.sseed, 0);  // 元数据块
void *addr1 = shm_get_subslot_addr(info.sbase, info.sseed, 1);  // 第1个sub-slot
```

---

### 3. Sub-slot释放接口

```c
int shm_release_subslot(u64 sbase, u64 sseed, u32 idx);
```

**功能**: Lazy模式释放sub-slot，在bitmap中标记释放

**参数**:
- `sbase`: Slot基础地址
- `sseed`: Slot随机化种子
- `idx`: Sub-slot索引

**返回值**:
- `0`: 成功
- `-ENODEV`: 内存池未初始化
- `-EINVAL`: 参数无效（idx=0或超出范围）

**说明**:
- Lazy释放：只在bitmap中清除标记，不立即回收内存
- 不能释放元数据块（idx=0）
- 内核异步回收所有空闲subslot的内存（待实现）

**示例**:
```c
int ret = shm_release_subslot(info.sbase, info.sseed, 1);
```

---

### 4. Slot释放接口

```c
int shm_release_slot(u64 sbase, u64 sseed);
```

**功能**: 直接回收整个slot，重随机化后加入空闲队列

**参数**:
- `sbase`: Slot基础地址
- `sseed`: Slot随机化种子

**返回值**:
- `0`: 成功
- `-ENODEV`: 内存池未初始化
- `-EINVAL`: Slot不存在

**说明**:
- 直接回收整个slot的内存和页表
- 重随机化seed
- 加入空闲Slot队列，服务下次Slot申请
- 删除Token映射

**示例**:
```c
int ret = shm_release_slot(info.sbase, info.sseed);
```

---

### 5. Slot扩展接口

```c
int shm_extend_slot(u64 sbase, u64 sseed, struct shm_slot_info *new_info);
```

**功能**: 当一个slot用完时，申请下一个slot

**参数**:
- `sbase`: 原Slot基础地址
- `sseed`: 原Slot随机化种子
- `new_info`: 输出参数，返回新Slot信息

**返回值**:
- `0`: 成功
- `-ENODEV`: 内存池未初始化
- `-EINVAL`: 参数无效
- `-ENOSPC`: 无可用Slot

**说明**:
- 新Slot使用相同的token
- 新Slot使用相同的subslot_size
- 新Slot加入原Slot的队列
- 第一个slot的元数据块中维护所有Slot队列（待实现）

**示例**:
```c
struct shm_slot_info new_info;
int ret = shm_extend_slot(info.sbase, info.sseed, &new_info);
if (ret == 0) {
    printf("Extended slot: sbase=%llx, sseed=%llx\n",
           new_info.sbase, new_info.sseed);
}
```

---

## 元数据块管理

### 元数据块结构

第0个sub-slot作为元数据块，包含：
- **bitmap**: 管理sub-slot使用情况
  - 每个bit对应一个sub-slot
  - bit=1表示已分配，bit=0表示空闲
  - 第0位（元数据块本身）始终为1

### 使用bitmap管理sub-slot

```c
// 在元数据块中访问bitmap
unsigned long *bitmap = slot->subslot_bitmap;

// 检查sub-slot是否已分配
if (test_bit(idx, bitmap)) {
    // sub-slot已分配
}

// 标记sub-slot为已分配
set_bit(idx, bitmap);

// 标记sub-slot为空闲（Lazy释放）
clear_bit(idx, bitmap);
```

---

## 内存分配策略

### Sub-slot大小

- **默认大小**: 2MB（`SHM_DEFAULT_SUBSLOT_SIZE`）
- **可配置**: 创建Slot时可指定subslot_size
- **固定大小**: 每个Slot内的sub-slot大小相同

### 内存分配粒度

- 由共享内存分配器分配，可自由调整粒度
- **单次分配的连续内存大小小于一个sub-slot**
- 进程可按需使用不同内存分配策略管理共享内存

---

## 使用流程示例

### 1. 申请Slot

```c
shm_token_t token = generate_token();  // 生成或协商token
struct shm_slot_info info;
int ret = shm_request_slot(token, 0, &info);  // 使用默认2MB sub-slot
```

### 2. 访问Sub-slot

```c
// 访问元数据块（第0个sub-slot）
void *metadata = shm_get_subslot_addr(info.sbase, info.sseed, 0);

// 访问第1个sub-slot
void *subslot1 = shm_get_subslot_addr(info.sbase, info.sseed, 1);

// 在sub-slot中分配内存（由用户态分配器管理）
// 例如：使用jemalloc/tcmalloc在sub-slot内部分配
```

### 3. 释放Sub-slot

```c
// Lazy释放
shm_release_subslot(info.sbase, info.sseed, 1);
```

### 4. Slot扩展

```c
// 当slot用完时
struct shm_slot_info new_info;
shm_extend_slot(info.sbase, info.sseed, &new_info);
```

### 5. 释放Slot

```c
// 释放整个slot
shm_release_slot(info.sbase, info.sseed);
```

---

## 注意事项

1. **Token管理**: Token需要进程间协商，内核不管理Token的生成
2. **元数据块**: 第0个sub-slot始终作为元数据块，不能用于数据存储
3. **Lazy释放**: Sub-slot释放是Lazy模式，内存异步回收
4. **Slot扩展**: 扩展的Slot使用相同token，形成Slot队列
5. **线程安全**: 所有接口都是线程安全的

---

## 待实现功能

1. **异步回收机制**: Sub-slot Lazy释放后的异步回收
2. **Slot队列管理**: 在元数据块中维护所有Slot队列
3. **地址随机化**: 当前返回物理地址，待实现随机化映射
4. **权限控制**: 进程访问权限管理

---

**最后更新**: 2024-11-10

