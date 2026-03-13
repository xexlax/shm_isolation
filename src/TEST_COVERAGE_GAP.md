# 未完成 / 待完善的模块测试

## 一、已有测试（当前状态）

| 测试 | 程序/脚本 | 状态 |
|------|-----------|------|
| **API 功能** | `test_api.c` + `test_api.sh` | ✅ 已接入：REQUEST_SLOT、REGISTER_SEED、GET_SUBSLOT_ADDR、RELEASE_SUBSLOT、EXTEND_SLOT、RELEASE_SLOT、多 slot |
| **进程隔离** | `test_isolation.c` + `test_isolation.sh` | ✅ 存在：单进程单/多 seed、进程隔离、共享 seed、非法 subslot 访问 |
| **RedZone / mmap 缺页** | `test_redzone_mmap.c` + `test_redzone.sh` | ✅ 已实现：mmap slot、合法区读写、RedZone 访问触发 SIGSEGV |

---

## 二、未完成或未接入的测试

### 1. 分配性能测试（test_alloc）

- **文件**: `userspace/test_alloc.c`
- **问题**: 仍使用 **malloc/free 占位**，未调用 SHM 设备 IOCTL。
- **待做**: 改为通过 REQUEST_SLOT / GET_SUBSLOT_ADDR 等真实 API 做分配与释放，再用 RDTSC 测 cycle。

### 2. RedZone / 越界保护测试

- **状态**: ✅ 已实现。内核 `shm_fault.c` 提供缺页 Hook 与 RedZone 检测；设备支持 `mmap`；用户态 `test_redzone_mmap.c` 验证合法区可访问、RedZone 访问触发 SIGSEGV。
- **运行**: 加载模块后执行 `sudo ./test_redzone.sh`（或 `sudo ./userspace/test_redzone_mmap`）。

### 3. 性能基准 / 微基准（bench_*）

- **文件**: `bench_perf.c`、`benchmark_baseline.c`、`bench_shm_cycles.c`（若存在）。
- **问题**: 是否已全部改为走 **真实 SHM 设备** 而非占位；是否已纳入脚本/文档的“正式测试流程”不明确。
- **待做**:  
  - 确认每个 bench 都基于 REQUEST_SLOT / GET_SUBSLOT_ADDR / RELEASE_SLOT 等真实路径。  
  - 在 RUN_TEST.md 或 TEST_INSTRUCTIONS 中写明如何跑性能测试、如何解读结果（如目标 < 300 cycles）。

### 4. 功能测试（文档列出但未单独覆盖）

- **不同大小分配**（4KB～1GB）：未看到专门的多尺寸分配测试脚本或固定用例。  
- **并发分配/释放**：无独立并发测试程序。  
- **内存泄漏检测**：无 Valgrind / 长期运行 + 计数 的测试脚本。

### 5. 压力与长时间测试

- **长时间运行**、**内存碎片化**、**高并发**：IMPLEMENTATION_STATUS 中列为待做，目前无对应脚本或自动化用例。

### 6. 遗留路径（shm_allocator 旧接口）

- **接口**: `shm_alloc()` / `shm_free()` / `shm_get_address(handle, pid)`（未接随机化与权限）。
- **现状**: 无专门测试是否仍能分配/释放、或是否需废弃/迁移到主路径。

---

## 三、建议优先级

1. **高**: 将 `test_alloc` 改为使用真实 SHM API，并确认 bench_* 使用真实路径且可复现。  
2. **高**: 若已实现 RedZone/缺页 Hook，补充 `test_redzone_mmap`（或等价）并加入 `test_api.sh` / 统一脚本。  
3. **中**: 在 RUN_TEST.md 中写明：如何跑 test_api、test_isolation、test_alloc、bench_*，以及“未完成测试”指向本文档。  
4. **中**: 增加简单并发测试（多进程/多线程 REQUEST_SLOT + RELEASE_SLOT）。  
5. **低**: 长时间/碎片化/高并发压力测试；遗留 handle 路径的专门测试或废弃说明。

---

## 四、统一测试入口（可选）

- 当前: `test_api.sh` 只跑 `test_api`；`test_isolation.sh` 只跑 `test_isolation`。  
- 建议: 增加 `run_tests.sh`（或扩展现有脚本），依次执行：  
  - 模块加载检查  
  - `test_api`  
  - `test_isolation`  
  - （可选）`test_alloc`、`bench_*`、RedZone 测试  
 并在文档中说明哪些测试为“必须通过”、哪些为“可选/实验”。
