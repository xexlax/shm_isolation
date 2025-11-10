# 测试说明

## 快速测试

由于需要root权限，请使用以下方式之一：

### 方法1：使用提供的脚本（推荐）

```bash
cd /home/zxy/src/shm/src
sudo ./load_and_test.sh
```

### 方法2：手动执行

#### 1. 加载内核模块

```bash
cd /home/zxy/src/shm/src
sudo insmod kernel/shm_isolation.ko
```

#### 2. 检查模块状态

```bash
# 查看已加载的模块
lsmod | grep shm_isolation

# 查看模块信息
modinfo kernel/shm_isolation.ko

# 查看内核日志
sudo dmesg | tail -50
```

#### 3. 运行测试程序

```bash
# 性能测试
sudo ./userspace/test_alloc

# 隔离性测试
sudo ./userspace/test_isolation
```

#### 4. 卸载模块

```bash
sudo rmmod shm_isolation
```

## 测试结果说明

### 当前状态

- ✅ **构建成功**: 内核模块和测试程序已成功编译
- ⚠️ **占位实现**: 测试程序当前使用 `malloc/free` 作为占位函数
- ⚠️ **功能待实现**: 内核模块的核心功能（分配器、映射、访问控制、隔离）需要进一步实现

### 预期行为

当完整实现后：
- `test_alloc`: 应该显示分配/释放操作 < 300 CPU cycles
- `test_isolation`: 应该验证进程间隔离和RedZone保护

### 注意事项

1. **权限要求**: 所有操作需要root权限
2. **内核版本**: 当前针对 6.8.0-45-generic 编译
3. **测试环境**: 建议在虚拟机中测试，避免影响主机系统
4. **调试**: 使用 `dmesg` 查看内核日志输出

## 故障排除

### 模块加载失败

```bash
# 查看详细错误信息
sudo dmesg | tail -50

# 检查内核版本兼容性
uname -r
modinfo kernel/shm_isolation.ko | grep vermagic
```

### 测试程序无法运行

```bash
# 检查文件权限
ls -l userspace/test_*

# 检查依赖
ldd userspace/test_alloc
```

### 清理和重新构建

```bash
# 卸载模块（如果已加载）
sudo rmmod shm_isolation

# 清理并重新构建
cd /home/zxy/src/shm/src
./build.sh clean  # 如果Makefile支持
cd kernel && make clean && cd ..
./build.sh
```

