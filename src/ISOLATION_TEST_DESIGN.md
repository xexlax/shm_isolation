# 进程间内存隔离测试设计文档

## 概述

本文档描述了进程间内存隔离的测试设计，包括测试用例、实现机制和使用方法。

## 设计原理

### 访问控制机制

1. **Seed注册机制**：
   - 进程通过 `shm_register_seed()` 注册对某个slot的访问权限
   - 每个进程可以持有多个seed（对应多个slot）
   - Seed存储在slot的进程权限红黑树中

2. **访问验证**：
   - 在 `shm_get_subslot_addr()` 中检查进程是否有权限访问slot
   - 只有持有正确seed的进程才能访问对应的slot
   - 访问控制基于先前映射的规则（稀疏分配策略）

3. **隔离保证**：
   - 进程A持有seed_A，只能访问slot_A
   - 进程B持有seed_B，只能访问slot_B
   - 进程A无法访问slot_B（即使知道sbase和sseed）

## 测试用例

### 测试1: 单进程单seed
**目的**：验证单个进程持有单个seed时可以正常访问slot

**步骤**：
1. 进程申请slot
2. 注册seed
3. 访问合法subslot
4. 验证访问成功

**预期结果**：进程可以成功访问自己的slot

### 测试2: 单进程多seed
**目的**：验证单个进程可以持有多个seed，访问多个slot

**步骤**：
1. 进程申请slot1和slot2
2. 注册两个seed
3. 访问两个slot的subslot
4. 验证都可以访问

**预期结果**：进程可以同时访问多个slot

### 测试3: 进程隔离
**目的**：验证不同进程持有不同seed时，进程A不能访问进程B的slot

**步骤**：
1. 进程A申请slot_A，注册seed_A
2. 进程B申请slot_B，注册seed_B
3. 进程A尝试访问slot_B
4. 进程B尝试访问slot_A
5. 验证访问被拒绝

**预期结果**：
- 进程A可以访问slot_A，但不能访问slot_B
- 进程B可以访问slot_B，但不能访问slot_A

### 测试4: 共享seed访问
**目的**：验证多个进程可以共享同一个seed，访问同一个slot

**步骤**：
1. 进程A申请slot，注册seed
2. 进程B注册相同的seed
3. 两个进程都尝试访问slot
4. 验证都可以访问

**预期结果**：两个进程都可以访问同一个slot

### 测试5: 非法subslot访问
**目的**：验证进程持有seed后，访问非法subslot应该失败

**步骤**：
1. 进程申请slot，注册seed
2. 遍历所有可能的subslot索引
3. 验证只有合法的subslot可以访问

**预期结果**：
- 合法subslot（20%）可以访问
- 非法subslot（80%）访问失败

## 实现细节

### 内核模块

#### shm_access_control.c
- `shm_register_seed()`: 注册进程对slot的访问权限
- `shm_unregister_seed()`: 注销进程对slot的访问权限
- `shm_check_access()`: 检查进程是否有权限访问slot
- `shm_cleanup_slot_access()`: 清理slot的所有进程访问权限

#### shm_api.c
- `shm_get_subslot_addr()`: 添加了进程权限检查
- `shm_release_slot()`: 清理进程访问权限

#### shm_device.c
- `SHM_IOC_REGISTER_SEED`: IOCTL命令，注册seed
- `SHM_IOC_UNREGISTER_SEED`: IOCTL命令，注销seed

### 用户态测试程序

#### test_isolation.c
- `test_single_process_single_seed()`: 测试1
- `test_single_process_multiple_seeds()`: 测试2
- `test_process_isolation()`: 测试3
- `test_shared_seed_access()`: 测试4
- `test_invalid_subslot_access()`: 测试5

## 使用方法

### 编译
```bash
cd /home/zxy/src/shm/src
./build.sh
```

### 运行测试
```bash
# 运行所有测试
./test_isolation.sh

# 或直接运行测试程序
cd userspace
./test_isolation          # 运行所有测试
./test_isolation 1        # 只运行测试1
./test_isolation 2        # 只运行测试2
./test_isolation 3        # 只运行测试3
./test_isolation 4        # 只运行测试4
./test_isolation 5        # 只运行测试5
```

## 数据结构

### struct shm_process_access
```c
struct shm_process_access {
    pid_t pid;              /* 进程ID */
    u32 slot_id;            /* Slot ID */
    u64 seed;               /* 访问种子 */
    struct rb_node node;    /* 红黑树节点 */
};
```

### struct shm_seed_register
```c
struct shm_seed_register {
    uint64_t sbase;         /* Slot基地址 */
    uint64_t sseed;         /* Slot种子 */
    pid_t pid;              /* 进程ID（0表示当前进程） */
};
```

## 安全机制

1. **进程隔离**：不同进程持有不同seed，无法访问彼此的slot
2. **稀疏分配**：只有20%的subslot是合法的，80%是陷阱
3. **权限检查**：每次访问subslot时都检查进程权限
4. **Seed验证**：验证进程持有的seed是否与slot的seed匹配

## 注意事项

1. **进程退出**：进程退出时不会自动清理seed注册，需要显式调用 `shm_unregister_seed()`
2. **Slot释放**：释放slot时会自动清理所有进程访问权限
3. **并发访问**：使用读写锁保护进程权限树，支持并发访问
4. **错误处理**：访问被拒绝时返回NULL，用户态需要检查返回值

## 未来改进

1. **自动清理**：进程退出时自动清理seed注册
2. **权限继承**：支持进程间权限传递
3. **访问日志**：记录访问日志，便于调试和安全审计
4. **性能优化**：优化权限检查的性能，减少锁竞争

