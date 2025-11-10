# API测试脚本使用说明

## 概述

根据API文档创建的测试脚本，用于测试所有共享内存API接口功能。

## 文件说明

- `kernel/shm_device.c`: 字符设备驱动，提供用户态接口
- `userspace/test_api.c`: API测试程序
- `test_api.sh`: 自动化测试脚本

## 使用方法

### 1. 编译项目

```bash
cd /home/zxy/src/shm/src
./build.sh
```

### 2. 加载内核模块

```bash
sudo insmod kernel/shm_isolation.ko
```

加载成功后，会自动创建设备文件 `/dev/shm_isolation`。

### 3. 运行测试

#### 方法1：使用测试脚本（推荐）

```bash
sudo ./test_api.sh
```

#### 方法2：手动运行

```bash
sudo ./userspace/test_api
```

### 4. 查看结果

测试程序会输出详细的测试结果，包括：
- 每个API接口的测试结果
- 测试通过/失败统计
- 内核日志信息

## 测试内容

### Test 1: Slot申请
- 通过token申请Slot
- 验证返回的SBase、SSeed、Idx等信息

### Test 2: Sub-slot访问
- 获取元数据块地址（idx=0）
- 获取第1个sub-slot地址（idx=1）

### Test 3: Sub-slot释放
- Lazy模式释放sub-slot
- 验证bitmap标记清除

### Test 4: Slot扩展
- 当slot用完时申请下一个slot
- 验证新slot的信息

### Test 5: 多个Slot申请
- 连续申请多个slot
- 验证token管理

### Test 6: Slot释放
- 释放整个slot
- 验证重随机化和空闲队列

## IOCTL接口说明

### SHM_IOC_REQUEST_SLOT
申请Slot，输入token和subslot_size，返回slot信息。

### SHM_IOC_GET_SUBSLOT_ADDR
获取sub-slot地址，输入sbase、sseed、idx，返回地址。

### SHM_IOC_RELEASE_SUBSLOT
释放sub-slot，输入sbase、sseed、idx。

### SHM_IOC_RELEASE_SLOT
释放整个slot，输入sbase、sseed。

### SHM_IOC_EXTEND_SLOT
扩展slot，输入sbase、sseed，返回新slot信息。

## 故障排除

### 设备文件不存在

```bash
# 检查模块是否加载
lsmod | grep shm_isolation

# 检查设备文件
ls -l /dev/shm_isolation

# 如果不存在，检查内核日志
sudo dmesg | tail -50
```

### 测试失败

```bash
# 查看详细错误信息
sudo dmesg | tail -50

# 检查权限
ls -l /dev/shm_isolation
# 应该显示：crw-rw-rw- 或 crw-r--r--
```

### 重新加载模块

```bash
# 卸载模块
sudo rmmod shm_isolation

# 重新加载
sudo insmod kernel/shm_isolation.ko

# 验证设备文件
ls -l /dev/shm_isolation
```

## 预期输出

成功运行后，应该看到类似以下输出：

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

...

=== Test Summary ===
Total tests: 6
Passed: 6
Failed: 0

✓ All tests passed!
```

## 注意事项

1. **需要root权限**: 所有操作需要root权限
2. **模块必须先加载**: 测试前确保内核模块已加载
3. **设备文件权限**: 确保 `/dev/shm_isolation` 存在且可访问
4. **内核日志**: 使用 `dmesg` 查看详细的内核日志

## 下一步

测试通过后，可以：
1. 实现地址随机化功能
2. 实现权限控制功能
3. 实现异步回收机制
4. 进行性能测试

---

**最后更新**: 2024-11-10

