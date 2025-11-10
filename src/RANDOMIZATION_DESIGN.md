# 随机化加密中Subslot数量设计指南

## 设计目标

实现**稀疏分配策略**（Sparse Allocation Strategy），通过以下机制增强安全性：

1. **合法Subslot稀疏分布**：一个slot包含N个subslot，但只有M个是合法的（M < N）
2. **位置随机化**：合法subslot的位置通过seed随机化，攻击者无法预测
3. **访问验证**：只有知道正确seed和合法idx的进程才能访问
4. **陷阱机制**：访问非法subslot触发错误，阻止攻击

## Subslot数量设计原则

### 1. 安全性考虑

#### 1.1 稀疏度设计

**公式**：
```
稀疏度 = (N - M) / N
```

**建议值**：
- **最小稀疏度**: 50% (一半subslot是陷阱)
- **推荐稀疏度**: 70-80% (大部分是陷阱)
- **最大稀疏度**: 90% (极端安全场景)

**示例**：
- N = 10, M = 2 → 稀疏度 = 80% (8个陷阱subslot)
- N = 20, M = 4 → 稀疏度 = 80% (16个陷阱subslot)
- N = 100, M = 10 → 稀疏度 = 90% (90个陷阱subslot)

#### 1.2 随机化空间

**合法subslot位置随机化**：
```c
// 使用seed生成合法subslot的索引
u32 valid_indices[M];  // M个合法索引
for (i = 0; i < M; i++) {
    valid_indices[i] = hash(seed, i) % N;
    // 确保不重复
}
```

**攻击难度**：
- 攻击者需要猜测M个合法位置
- 猜测概率：1 / C(N, M) （组合数）
- 例如：N=20, M=4 → 概率 ≈ 1/4845 ≈ 0.02%

### 2. 性能考虑

#### 2.1 内存开销

**内存浪费率**：
```
浪费率 = (N - M) * subslot_size / (N * subslot_size) = (N - M) / N
```

**权衡**：
- 稀疏度高 → 安全性高，但内存浪费大
- 稀疏度低 → 内存效率高，但安全性降低

**建议**：
- 对于高安全场景：接受70-80%的内存浪费
- 对于一般场景：50-60%的内存浪费即可

#### 2.2 访问性能

**验证开销**：
```c
// 访问时需要验证idx是否合法
bool is_valid_subslot(u32 idx, u64 seed, u32 num_sublots, u32 num_valid) {
    // 使用seed重新计算合法索引
    // 检查idx是否在合法列表中
    // O(M)时间复杂度，M通常较小（2-10）
}
```

**优化**：
- 使用位图快速验证（O(1)）
- 预计算合法索引表
- 使用哈希表加速查找

### 3. 具体设计方案

#### 方案A：固定稀疏度（推荐）

**配置**：
```c
#define SHM_DEFAULT_SLOT_SUBSLOTS 20      /* 总subslot数 */
#define SHM_VALID_SUBSLOTS_RATIO 0.2      /* 合法subslot比例：20% */
#define SHM_VALID_SUBSLOTS_MIN 2          /* 最少合法subslot数 */
```

**计算**：
```c
u32 num_sublots = SHM_DEFAULT_SLOT_SUBSLOTS;  // 20
u32 num_valid = max(num_sublots * SHM_VALID_SUBSLOTS_RATIO, 
                    SHM_VALID_SUBSLOTS_MIN);  // 4
u32 num_traps = num_sublots - num_valid;      // 16
```

**优点**：
- 配置简单
- 稀疏度可控
- 内存浪费可预测

**缺点**：
- 灵活性较低

#### 方案B：动态稀疏度

**配置**：
```c
// 根据安全级别动态调整
enum security_level {
    SECURITY_LOW = 0,    // 稀疏度50%
    SECURITY_MEDIUM = 1, // 稀疏度70%
    SECURITY_HIGH = 2   // 稀疏度90%
};
```

**计算**：
```c
u32 calculate_valid_sublots(u32 total, enum security_level level) {
    float ratio[] = {0.5, 0.3, 0.1};  // 合法比例
    return total * ratio[level];
}
```

**优点**：
- 灵活性高
- 可根据场景调整
- 平衡安全性和性能

**缺点**：
- 实现复杂
- 需要额外配置

#### 方案C：幂次稀疏度（推荐用于高安全场景）

**配置**：
```c
// 使用2的幂次，便于位操作优化
#define SHM_DEFAULT_SLOT_SUBSLOTS 32      /* 2^5 */
#define SHM_VALID_SUBSLOTS_COUNT 4        /* 固定4个合法subslot */
```

**优点**：
- 位操作优化方便
- 验证速度快
- 内存对齐友好

**缺点**：
- 稀疏度固定（87.5%）

## 实现建议

### 1. 数据结构设计

```c
struct shm_slot {
    u32 slot_id;
    u64 seed;                    /* 随机化种子 */
    u32 num_sublots;              /* 总subslot数：N */
    u32 num_valid_sublots;        /* 合法subslot数：M */
    u32 *valid_indices;           /* 合法索引数组（M个） */
    unsigned long *valid_bitmap;  /* 合法索引位图（快速验证） */
    // ... 其他字段
};
```

### 2. 合法Subslot生成

```c
/**
 * 生成合法subslot索引
 * 使用seed确保随机性和可重现性
 */
static int generate_valid_indices(struct shm_slot *slot)
{
    u32 i, j, idx;
    u64 hash;
    bool used[slot->num_sublots];
    
    /* 初始化 */
    memset(used, 0, sizeof(used));
    slot->valid_indices = kmalloc(slot->num_valid_sublots * sizeof(u32), GFP_KERNEL);
    if (!slot->valid_indices)
        return -ENOMEM;
    
    /* 初始化位图 */
    slot->valid_bitmap = kzalloc(BITS_TO_LONGS(slot->num_sublots) * 
                                 sizeof(unsigned long), GFP_KERNEL);
    if (!slot->valid_bitmap) {
        kfree(slot->valid_indices);
        return -ENOMEM;
    }
    
    /* 生成M个不重复的合法索引 */
    for (i = 0; i < slot->num_valid_sublots; i++) {
        do {
            /* 使用seed和i生成哈希值 */
            hash = slot->seed ^ (i * 0x9e3779b9);
            hash = hash ^ (hash >> 16);
            hash = hash ^ (hash >> 8);
            idx = hash % slot->num_sublots;
        } while (used[idx]);  /* 确保不重复 */
        
        used[idx] = true;
        slot->valid_indices[i] = idx;
        set_bit(idx, slot->valid_bitmap);
    }
    
    return 0;
}
```

### 3. 访问验证

```c
/**
 * 验证subslot索引是否合法
 * O(1)时间复杂度（使用位图）
 */
static bool is_valid_subslot(struct shm_slot *slot, u32 idx)
{
    if (idx >= slot->num_sublots)
        return false;
    
    /* 快速位图验证 */
    return test_bit(idx, slot->valid_bitmap);
}

/**
 * 获取subslot地址（带验证）
 */
void *shm_get_subslot_addr(u64 sbase, u64 sseed, u32 idx)
{
    struct shm_slot *slot;
    void *addr;
    
    slot = find_slot_by_base_seed(sbase, sseed);
    if (!slot)
        return NULL;
    
    /* 验证索引合法性 */
    if (!is_valid_subslot(slot, idx)) {
        pr_warn("SHM: Invalid subslot access attempt: idx=%u\n", idx);
        return NULL;  /* 或触发安全事件 */
    }
    
    /* 计算地址 */
    addr = (char *)slot->base_addr + (idx * slot->subslot_size);
    return addr;
}
```

### 4. 配置参数建议

```c
/* 推荐配置（平衡安全性和性能） */
#define SHM_DEFAULT_SLOT_SUBSLOTS 20       /* 总subslot数 */
#define SHM_VALID_SUBSLOTS_RATIO 0.2      /* 20%合法，80%陷阱 */
#define SHM_VALID_SUBSLOTS_MIN 2          /* 最少2个合法subslot */

/* 高安全配置 */
#define SHM_HIGH_SECURITY_SLOT_SUBSLOTS 32
#define SHM_HIGH_SECURITY_VALID_RATIO 0.1  /* 10%合法，90%陷阱 */

/* 性能优先配置 */
#define SHM_PERF_SLOT_SUBSLOTS 10
#define SHM_PERF_VALID_RATIO 0.5           /* 50%合法，50%陷阱 */
```

## 安全性分析

### 攻击场景1：暴力猜测

**攻击方式**：攻击者尝试所有可能的idx值

**防护**：
- 稀疏度80% → 80%的猜测会触发陷阱
- 记录非法访问，触发安全响应
- 限制访问频率

**效果**：攻击成本高，容易被检测

### 攻击场景2：Seed泄露

**防护**：
- Seed定期轮换
- 不同进程使用不同seed
- Seed存储在安全区域

**效果**：即使seed泄露，攻击者仍需要知道合法索引

### 攻击场景3：内存扫描

**防护**：
- 合法subslot位置随机化
- 陷阱subslot填充随机数据
- 访问陷阱subslot触发错误

**效果**：内存扫描无法区分合法和陷阱subslot

## 性能影响评估

### 内存开销

| 配置 | 总Subslot | 合法Subslot | 内存浪费 | 安全性 |
|------|-----------|-------------|----------|--------|
| 低安全 | 10 | 5 | 50% | ⭐⭐ |
| 中安全 | 20 | 4 | 80% | ⭐⭐⭐⭐ |
| 高安全 | 32 | 4 | 87.5% | ⭐⭐⭐⭐⭐ |

### CPU开销

- **验证开销**：O(1)位图检查，< 10 cycles
- **生成开销**：O(M)索引生成，仅在slot创建时
- **访问开销**：增加1次位图检查，< 5%性能损失

## 推荐配置

### 默认配置（推荐）

```c
#define SHM_DEFAULT_SLOT_SUBSLOTS 20
#define SHM_VALID_SUBSLOTS_RATIO 0.2  // 20%合法，80%陷阱
```

**特点**：
- 平衡安全性和性能
- 内存浪费80%（可接受）
- 攻击难度：1/C(20,4) ≈ 0.02%

### 高安全配置

```c
#define SHM_DEFAULT_SLOT_SUBSLOTS 32
#define SHM_VALID_SUBSLOTS_RATIO 0.125  // 12.5%合法，87.5%陷阱
```

**特点**：
- 极高安全性
- 内存浪费87.5%
- 攻击难度：1/C(32,4) ≈ 0.0003%

## 实施步骤

1. **修改slot结构**：添加`num_valid_sublots`和`valid_bitmap`
2. **实现索引生成**：在`shm_request_slot`中生成合法索引
3. **实现访问验证**：在`shm_get_subslot_addr`中添加验证
4. **添加安全日志**：记录非法访问尝试
5. **性能测试**：验证性能影响在可接受范围内

---

**总结**：推荐使用**20个总subslot，4个合法subslot（20%合法率）**的配置，在安全性和性能之间取得良好平衡。

