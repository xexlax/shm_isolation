# 高性能细粒度强隔离共享内存 - 代码框架

## 项目结构

```
代码框架/
├── kernel/              # 内核模块代码
│   ├── shm_core.h      # 核心数据结构定义
│   ├── shm_pool.c      # 共享内存池管理（部分实现）
│   ├── shm_allocator.c # 内存分配器（待实现）
│   ├── shm_mapping.c   # 随机化映射（待实现）
│   ├── shm_access_control.c  # 访问权限管理（待实现）
│   ├── shm_isolation.c # 内存隔离保护（待实现）
│   └── Makefile        # 内核模块Makefile
├── userspace/          # 用户态测试程序
│   ├── test_alloc.c    # 分配性能测试
│   └── test_isolation.c # 隔离性测试
├── build.sh            # 编译脚本
└── README.md           # 本文件
```

## 快速开始

### 1. 环境准备

```bash
# 安装内核开发工具
sudo apt-get install build-essential linux-headers-$(uname -r)

# 安装调试工具
sudo apt-get install gdb valgrind perf
```

### 2. 编译

```bash
chmod +x build.sh
./build.sh
```

### 3. 加载模块（需要root权限）

```bash
sudo insmod kernel/shm_isolation.ko
```

### 4. 运行测试

```bash
# 性能测试
sudo ./userspace/test_alloc

# 隔离性测试
sudo ./userspace/test_isolation
```

### 5. 查看日志

```bash
sudo dmesg | tail -50
```

### 6. 卸载模块

```bash
sudo rmmod shm_isolation
```

## 开发指南

### 待实现模块

1. **shm_allocator.c**: 实现多级内存分配器
   - 快速路径优化（< 300 cycle）
   - 不同粒度的分配策略

2. **shm_mapping.c**: 实现随机化映射机制
   - 地址空间布局随机化
   - Seed生成和验证
   - 稀疏分布策略

3. **shm_access_control.c**: 实现访问权限管理
   - 进程-Slot权限映射
   - Seed分发机制

4. **shm_isolation.c**: 实现内存隔离保护
   - RedZone设置
   - 页表权限管理
   - 异常处理

### 关键数据结构

参考 `kernel/shm_core.h` 中的定义：
- `struct shm_pool`: 共享内存池
- `struct shm_slot`: Slot区域
- `struct shm_subslot`: Subslot单元
- `struct shm_process_access`: 进程访问权限

### 性能目标

- 分配/释放操作: < 300 CPU cycles
- 访问延迟损耗: ≤ 5%

### 安全目标

- 进程间完全隔离
- RedZone捕获越界访问
- 随机化提高攻击难度

## 调试技巧

### 内核调试

```bash
# 使用printk输出调试信息
pr_info("Debug: value = %d\n", value);

# 查看内核日志
sudo dmesg -w

# 使用GDB调试（需要配置KGDB）
```

### 性能分析

```bash
# 使用perf分析性能
sudo perf record ./userspace/test_alloc
sudo perf report

# 使用valgrind检查内存问题
valgrind --tool=memcheck ./userspace/test_alloc
```

## 注意事项

1. **权限要求**: 内核模块操作需要root权限
2. **内核版本**: 确保内核版本兼容（推荐5.15+）
3. **测试环境**: 建议在虚拟机中测试，避免影响主机系统
4. **代码审查**: 内核代码需要仔细测试，避免系统崩溃

## 参考资源

- Linux内核文档: https://www.kernel.org/doc/html/latest/
- 内核模块开发指南: https://www.kernel.org/doc/html/latest/kernel-hacking/hacking.html
- 性能分析工具: https://perf.wiki.kernel.org/

## 许可证

本项目用于学术研究目的。


