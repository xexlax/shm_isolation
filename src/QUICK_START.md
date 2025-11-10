# 快速开始 - 运行测试

## 一键运行测试

由于需要root权限，请在终端中执行以下命令：

```bash
cd /home/zxy/src/shm/src

# 步骤1: 加载内核模块
sudo insmod kernel/shm_isolation.ko

# 步骤2: 运行测试
sudo ./test_api.sh
```

## 详细步骤

### 1. 检查环境

```bash
./check_env.sh
```

这个脚本会检查：
- 编译产物是否存在
- 模块是否已加载
- 设备文件是否存在
- 当前用户权限

### 2. 加载模块

```bash
sudo insmod kernel/shm_isolation.ko
```

**验证加载成功**:
```bash
# 检查模块
lsmod | grep shm_isolation

# 检查设备文件
ls -l /dev/shm_isolation

# 查看内核日志
sudo dmesg | tail -20
```

### 3. 运行测试

**使用测试脚本（推荐）**:
```bash
sudo ./test_api.sh
```

**或直接运行测试程序**:
```bash
sudo ./userspace/test_api
```

### 4. 查看结果

测试程序会输出详细的测试结果。如果遇到问题，查看内核日志：

```bash
sudo dmesg | tail -50
```

## 预期输出

成功运行后应该看到：

```
=== SHM API Test Suite ===

=== Test 1: Request Slot ===
  Token: 0x1234567890abcdef
  ...
  ✓ PASS

=== Test 2: Get Sub-slot Address ===
  ...
  ✓ PASS

...

=== Test Summary ===
Total tests: 6
Passed: 6
Failed: 0

✓ All tests passed!
```

## 常见问题

### Q: 提示"模块未加载"
**A**: 运行 `sudo insmod kernel/shm_isolation.ko`

### Q: 提示"设备文件不存在"
**A**: 模块加载后会自动创建，检查模块是否成功加载

### Q: 提示"Permission denied"
**A**: 确保使用 `sudo` 运行测试

### Q: 测试失败
**A**: 查看内核日志 `sudo dmesg | tail -50` 获取详细错误信息

## 清理

测试完成后卸载模块：

```bash
sudo rmmod shm_isolation
```

---

**注意**: 所有操作都需要root权限，请在终端中使用sudo执行命令。

