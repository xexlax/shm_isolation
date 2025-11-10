# 运行测试指南

## 快速开始

由于需要root权限，请按照以下步骤操作：

### 步骤1: 加载内核模块

```bash
cd /home/zxy/src/shm/src
sudo insmod kernel/shm_isolation.ko
```

**验证模块加载**:
```bash
# 检查模块是否加载
lsmod | grep shm_isolation

# 检查设备文件是否创建
ls -l /dev/shm_isolation

# 查看内核日志
sudo dmesg | tail -20
```

### 步骤2: 运行测试

**方法1: 使用测试脚本（推荐）**
```bash
sudo ./test_api.sh
```

**方法2: 直接运行测试程序**
```bash
sudo ./userspace/test_api
```

### 步骤3: 查看结果

测试程序会输出详细的测试结果。如果测试失败，可以查看内核日志：

```bash
sudo dmesg | tail -50
```

## 预期输出

成功运行后应该看到类似以下输出：

```
=== SHM API Test Suite ===

=== Test 1: Request Slot ===
  Token: 0x1234567890abcdef
  Subslot size: 0 (0=default)
  Result: sbase=0x..., sseed=0x..., idx=0
  Subslot size: 2097152 bytes, Num subslots: ...
  ✓ PASS

=== Test 2: Get Sub-slot Address ===
  Metadata block (idx=0): 0x...
  Sub-slot 1 (idx=1): 0x...
  ✓ PASS

=== Test 3: Release Sub-slot ===
  Released sub-slot idx=1
  ✓ PASS

=== Test 4: Extend Slot ===
  Original slot: sbase=0x..., sseed=0x...
  Extended slot: sbase=0x..., sseed=0x..., idx=...
  ✓ PASS

=== Test 6: Multiple Slot Requests ===
  Slot 0: token=0x..., idx=...
  Slot 1: token=0x..., idx=...
  ...
  Successfully allocated X/5 slots
  ✓ PASS

=== Test 5: Release Slot ===
  Released slot: sbase=0x..., sseed=0x...
  ✓ PASS

=== Test Summary ===
Total tests: 6
Passed: 6
Failed: 0

✓ All tests passed!
```

## 故障排除

### 问题1: 模块加载失败

**症状**: `insmod` 返回错误

**解决方法**:
```bash
# 查看详细错误信息
sudo dmesg | tail -50

# 检查内核版本兼容性
uname -r
modinfo kernel/shm_isolation.ko | grep vermagic

# 如果模块已加载，先卸载
sudo rmmod shm_isolation
```

### 问题2: 设备文件不存在

**症状**: `/dev/shm_isolation` 不存在

**解决方法**:
```bash
# 检查模块是否加载
lsmod | grep shm_isolation

# 如果未加载，加载模块
sudo insmod kernel/shm_isolation.ko

# 检查内核日志
sudo dmesg | grep -i "shm.*device"
```

### 问题3: 权限错误

**症状**: `Permission denied` 或 `Operation not permitted`

**解决方法**:
```bash
# 确保使用sudo运行
sudo ./test_api.sh

# 检查设备文件权限
ls -l /dev/shm_isolation

# 如果权限不对，可以手动设置（不推荐）
sudo chmod 666 /dev/shm_isolation
```

### 问题4: 测试失败

**症状**: 测试返回错误码或失败

**解决方法**:
```bash
# 查看详细错误信息
sudo dmesg | tail -50

# 检查内核日志中的错误
sudo dmesg | grep -i "error\|fail\|warn" | tail -20

# 重新加载模块
sudo rmmod shm_isolation
sudo insmod kernel/shm_isolation.ko
sudo ./test_api.sh
```

## 清理

测试完成后，可以卸载模块：

```bash
sudo rmmod shm_isolation
```

## 注意事项

1. **需要root权限**: 所有操作都需要sudo权限
2. **模块必须先加载**: 测试前确保模块已成功加载
3. **设备文件**: 模块加载后会自动创建 `/dev/shm_isolation`
4. **内核日志**: 使用 `dmesg` 查看详细的内核日志信息

## 下一步

测试通过后，可以：
1. 实现地址随机化功能
2. 实现权限控制功能  
3. 实现异步回收机制
4. 进行性能测试和优化

---

**提示**: 如果无法直接运行sudo命令，请在终端中手动执行上述命令。

