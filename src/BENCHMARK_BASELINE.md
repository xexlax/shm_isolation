# 性能对比Baseline选择指南

## 性能目标回顾

根据研究计划，您的系统需要满足：
- **分配/释放操作**: < 300 CPU cycles
- **访问延迟损耗**: ≤ 5%（相对于普通内存访问）

## Baseline选择策略

### 1. 主要Baseline（必须对比）

#### 1.1 POSIX共享内存 (`shm_open` + `mmap`)

**为什么选择**:
- Linux标准共享内存接口
- 功能最接近（进程间共享内存）
- 广泛使用，有大量性能数据可参考

**实现方式**:
```c
// 创建共享内存
int fd = shm_open("/myshm", O_CREAT | O_RDWR, 0666);
ftruncate(fd, size);
void *addr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

// 释放
munmap(addr, size);
shm_unlink("/myshm");
```

**对比指标**:
- 创建/映射耗时（cycles）
- 访问延迟（cycles）
- 内存开销

**适用场景**: 作为**主要baseline**，因为功能最相似

---

#### 1.2 System V共享内存 (`shmget` + `shmat`)

**为什么选择**:
- 传统Unix共享内存接口
- 性能特征与POSIX不同
- 提供不同的性能参考点

**实现方式**:
```c
// 创建
key_t key = ftok("/tmp", 'R');
int shmid = shmget(key, size, IPC_CREAT | 0666);
void *addr = shmat(shmid, NULL, 0);

// 释放
shmdt(addr);
shmctl(shmid, IPC_RMID, NULL);
```

**对比指标**:
- 创建/附加耗时
- 访问延迟
- 系统调用开销

**适用场景**: 作为**次要baseline**，展示与传统方案的对比

---

#### 1.3 匿名mmap (`mmap` + `MAP_ANONYMOUS`)

**为什么选择**:
- 代表"零开销"的理想情况
- 作为访问延迟的baseline（5%损耗的目标）
- 不涉及共享，但访问模式相似

**实现方式**:
```c
void *addr = mmap(NULL, size, PROT_READ | PROT_WRITE, 
                  MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
munmap(addr, size);
```

**对比指标**:
- **访问延迟**（这是5%损耗的基准）
- 分配延迟

**适用场景**: 作为**访问性能baseline**，衡量隔离机制的开销

---

### 2. 用户态内存分配器（参考对比）

#### 2.1 标准malloc/free

**为什么选择**:
- 代表用户态分配器的性能
- 不涉及系统调用
- 展示内核模块vs用户态的性能差异

**实现方式**:
```c
void *ptr = malloc(size);
free(ptr);
```

**对比指标**:
- 分配/释放延迟
- 内存开销

**适用场景**: 展示**内核实现vs用户态实现**的性能差异

---

#### 2.2 jemalloc / tcmalloc

**为什么选择**:
- 高性能用户态分配器
- 您的实现借鉴了其设计思想
- 展示优化后的性能水平

**实现方式**:
```c
// 需要链接jemalloc或tcmalloc库
void *ptr = je_malloc(size);  // jemalloc
// 或
void *ptr = tc_malloc(size);  // tcmalloc
```

**对比指标**:
- 分配性能
- 内存利用率
- 并发性能

**适用场景**: 展示**与高性能分配器的性能对比**

---

### 3. 高性能方案（可选对比）

#### 3.1 DPDK内存池

**为什么选择**:
- 用户态高性能内存管理
- 零拷贝、大页内存
- 展示极致性能场景

**适用场景**: 如果您的系统面向高性能场景，可以作为**性能上限参考**

---

## 推荐的Baseline组合

### 方案A: 标准对比（推荐）

| Baseline | 用途 | 优先级 |
|----------|------|--------|
| POSIX shm_open + mmap | 主要功能对比 | ⭐⭐⭐⭐⭐ |
| 匿名mmap | 访问延迟基准 | ⭐⭐⭐⭐⭐ |
| System V shmget | 传统方案对比 | ⭐⭐⭐ |
| malloc/free | 用户态参考 | ⭐⭐ |

**理由**: 
- POSIX shm是最接近的对比
- 匿名mmap是访问延迟的基准（5%损耗目标）
- System V提供传统方案参考
- malloc展示用户态性能

---

### 方案B: 全面对比

| Baseline | 用途 | 优先级 |
|----------|------|--------|
| POSIX shm_open + mmap | 主要功能对比 | ⭐⭐⭐⭐⭐ |
| 匿名mmap | 访问延迟基准 | ⭐⭐⭐⭐⭐ |
| System V shmget | 传统方案对比 | ⭐⭐⭐ |
| malloc/free | 用户态参考 | ⭐⭐ |
| jemalloc | 高性能参考 | ⭐⭐⭐ |
| tcmalloc | 高性能参考 | ⭐⭐⭐ |

**理由**: 更全面的性能对比，适合学术论文

---

## 性能测试指标

### 1. 分配/释放性能

**测试方法**:
```c
uint64_t start = rdtsc();
void *ptr = shm_alloc(size);  // 或baseline的分配函数
uint64_t end = rdtsc();
uint64_t cycles = end - start;
```

**对比指标**:
- **平均cycles**: 主要指标
- **P50/P95/P99延迟**: 展示性能分布
- **最小/最大cycles**: 展示性能范围

**测试大小**:
- 小对象: 4KB, 16KB, 64KB
- 中对象: 256KB, 1MB, 4MB
- 大对象: 16MB, 64MB, 256MB

---

### 2. 访问延迟

**测试方法**:
```c
// Baseline: 匿名mmap
void *baseline = mmap(..., MAP_ANONYMOUS, ...);
uint64_t baseline_latency = measure_access_latency(baseline);

// 您的系统
void *shm_addr = shm_get_subslot_addr(...);
uint64_t shm_latency = measure_access_latency(shm_addr);

double overhead = (shm_latency - baseline_latency) / baseline_latency * 100;
```

**对比指标**:
- **访问延迟cycles**: 读取/写入操作
- **延迟损耗百分比**: 目标 ≤ 5%
- **缓存性能**: L1/L2/L3命中率

**测试模式**:
- 顺序访问
- 随机访问
- 不同工作集大小

---

### 3. 并发性能

**测试方法**:
- 多线程并发分配/释放
- 多进程并发访问
- 锁竞争测试

**对比指标**:
- **吞吐量**: ops/sec
- **延迟分布**: P50/P95/P99
- **扩展性**: 线程数 vs 性能

---

### 4. 内存开销

**对比指标**:
- **元数据开销**: bitmap、slot结构等
- **内存利用率**: 实际可用内存/总内存
- **碎片率**: 内存碎片化程度

---

## 测试程序结构建议

### benchmark.c 结构

```c
// 1. Baseline测试函数
void benchmark_posix_shm(size_t size, int iterations);
void benchmark_sysv_shm(size_t size, int iterations);
void benchmark_anon_mmap(size_t size, int iterations);
void benchmark_malloc(size_t size, int iterations);

// 2. 您的系统测试函数
void benchmark_shm_isolation(size_t size, int iterations);

// 3. 对比测试
void compare_all_baselines(size_t size, int iterations);

// 4. 访问延迟测试
void benchmark_access_latency_all(void);
```

---

## 论文中的对比展示

### 表格格式建议

| 方案 | 分配延迟 (cycles) | 释放延迟 (cycles) | 访问延迟 (cycles) | 延迟损耗 (%) |
|------|------------------|------------------|------------------|-------------|
| 匿名mmap | 150 | 120 | 5 | 0% (baseline) |
| POSIX shm | 2500 | 1800 | 8 | 60% |
| System V shm | 2800 | 2000 | 9 | 80% |
| **您的系统** | **280** | **250** | **5.2** | **4%** |
| malloc | 180 | 150 | 5 | 0% |

### 图表建议

1. **柱状图**: 不同大小的分配延迟对比
2. **折线图**: 访问延迟损耗随工作集大小变化
3. **散点图**: 延迟分布（P50/P95/P99）
4. **热力图**: 并发性能（线程数 vs 吞吐量）

---

## 实施建议

### 阶段1: 实现基础Baseline测试

1. **POSIX shm测试** (必须)
2. **匿名mmap测试** (必须，访问延迟基准)
3. **System V shm测试** (推荐)

### 阶段2: 实现您的系统测试

1. 集成到现有测试框架
2. 使用相同的测试方法
3. 确保测试条件一致

### 阶段3: 对比分析

1. 收集所有baseline数据
2. 计算性能差异
3. 分析性能瓶颈
4. 优化您的实现

---

## 注意事项

1. **测试环境一致性**:
   - 相同的硬件平台
   - 相同的CPU频率（禁用turbo boost）
   - 相同的系统负载
   - 多次运行取平均值

2. **测试方法一致性**:
   - 相同的预热次数
   - 相同的测试迭代次数
   - 相同的统计方法

3. **公平对比**:
   - 考虑功能差异（隔离机制的开销）
   - 说明性能权衡（安全性 vs 性能）
   - 展示不同场景下的性能

---

## 推荐的最小Baseline集合

**必须包含**:
1. ✅ POSIX shm_open + mmap
2. ✅ 匿名mmap (访问延迟基准)

**强烈推荐**:
3. ✅ System V shmget
4. ✅ malloc/free

**可选**:
5. jemalloc/tcmalloc (如果强调高性能)

---

**总结**: 选择**POSIX shm**作为主要功能对比baseline，**匿名mmap**作为访问延迟基准，这样可以全面展示您的系统在功能相似性和性能开销方面的优势。

