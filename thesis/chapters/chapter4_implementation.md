# 第四章 具体实现

本章按模块介绍高性能细粒度强隔离共享内存系统的内核与用户态具体实现，包括内存池管理、地址映射、访问控制、Slot/Subslot API、字符设备驱动以及用户态调用方式。各模块对应源码与第三章给出的架构和接口一致，实现细节以当前代码为准，便于与实验与评估章节衔接。

## 4.1 实现架构与代码组织

### 4.1.1 内核模块划分

内核实现以 Linux 内核模块形式组织，主要源文件包括：

- **shm_core.h**  
  公共头文件，定义 Slot/Subslot、Pool、ProcessAccess 等核心数据结构，以及各模块对外 API 声明与配置常量（如 SHM_DEFAULT_SUBSLOT_SIZE、SHM_VALID_SUBSLOTS_RATIO、SHM_SVMA_ALLOC_SIZE 等）。

- **shm_pool.c**  
  共享内存池管理：物理内存池（SMR）的分配与释放、SVMA 的 vmalloc 预留、Subslot 级 bitmap、连续 Subslot 分配/释放与物理地址查询。

- **shm_mapping.c**  
  地址随机化与映射：物理地址到 SVMA 虚拟地址的映射、双向红黑树维护、SVMA 段（per-slot）的分配与释放。

- **shm_access_control.c**  
  进程–Slot 权限：process_tree 的增删查、REGISTER_SEED/UNREGISTER_SEED 实现、shm_check_access 供 GET_SUBSLOT_ADDR 调用。

- **shm_api.c**  
  Slot/Subslot 业务逻辑：REQUEST_SLOT、GET_SUBSLOT_ADDR、RELEASE_SUBSLOT、RELEASE_SLOT、EXTEND_SLOT，以及合法索引生成、元数据块初始化、Token–Slot 映射。

- **shm_fault.c**  
  缺页处理与 RedZone 检测：为 mmap 的 Slot 提供 `vm_ops->fault`，合法区间按需插入物理页，Slot 末尾 RedZone 区间返回 VM_FAULT_SIGSEGV；并导出 shm_mmap_slot_ctx、shm_slot_mmap_size、shm_get_vm_ops 供设备 mmap 使用。

- **shm_device.c**  
  字符设备与 IOCTL：设备注册、open/release、ioctl 分发与 copy_from_user/copy_to_user；并支持 mmap，按 slot_id 映射 Slot，使用 shm_fault 提供的 vm_ops。

- **shm_isolation-main.c**  
  模块入口：init 时依次初始化 pool、mapping、access_control、device；exit 时逆序清理。

各模块通过 shm_core.h 中的 extern 声明与函数调用协作，避免循环依赖；锁与并发策略在各自模块内局部化，如 pool 使用 pool_lock，mapping 使用 mapping_lock，Slot 使用 per-slot rwsem。

### 4.1.2 配置常量与可调参数

实现中与接口、性能、隔离相关的关键常量集中在 shm_core.h，例如：

- **SHM_DEFAULT_SUBSLOT_SIZE**  
  默认 Subslot 大小，2MB，与页表大页或分配粒度对齐，便于减少 TLB 与碎片。

- **SHM_DEFAULT_SLOT_SUBSLOTS**  
  每个 Slot 包含的 Subslot 数量（如 20），决定单 Slot 容量与合法索引规模。

- **SHM_VALID_SUBSLOTS_RATIO**  
  合法 Subslot 比例（如 0.2），与 SHM_VALID_SUBSLOTS_MIN 一起决定合法索引数量，影响稀疏度与攻击面。

- **SHM_POOL_SIZE**  
  物理内存池总大小（如 1GB），影响可同时存活的 Slot/Subslot 数量。

- **SHM_SVMA_ALLOC_SIZE**  
  SVMA 实际 vmalloc 大小（如 512MB），受内核 vmalloc 限制，决定 SHM_SVMA_NUM_SLOTS 与最大并发 Slot 数。

这些参数可根据部署环境与安全策略调优，在实验章节中可给出不同配置下的性能与隔离效果。

## 4.2 内存池管理模块（shm_pool）

### 4.2.1 职责与对外接口

内存池模块负责：  
（1）在模块加载时预分配一块连续的物理内存区域（SMR），作为所有 Subslot 的物理后备；  
（2）预留一块内核虚拟地址空间（SVMA），用于将物理 Subslot 映射到“稀疏”虚拟位置；  
（3）以 Subslot 为单位管理 SMR 的分配与释放，提供 alloc_contiguous_sublots、free_contiguous_sublots、get_subslot_physical_addr 供上层使用。

对外接口包括：  
- `int shm_pool_init(void)`  
  分配 g_shm_pool 结构、SMR（见下）、SVMA 与相关 bitmap，初始化空闲队列与 Token 树，并初始化 Slot 数组（refcount=0）。  
- `void shm_pool_cleanup(void)`  
  释放 SVMA、SMR 与 pool 结构。  
- `int alloc_contiguous_sublots(u32 count)`  
  在 SMR 的 bitmap 中分配 count 个连续 Subslot，返回起始 Subslot ID；失败返回负数。  
- `void free_contiguous_sublots(u32 start_id, u32 count)`  
  将 [start_id, start_id+count) 的 bitmap 位清零。  
- `void *get_subslot_physical_addr(u32 subslot_id)`  
  根据 Subslot ID 计算其在 SMR 中的物理地址（或内核可访问的虚拟地址）并返回。

### 4.2.2 物理内存池（SMR）分配策略

SMR 的分配采用“大块优先、分块降级”的策略，以兼顾连续性与可分配性：

1. **优先尝试 alloc_pages 大块**  
   按从大到小 order 尝试分配，例如从可表示 SHM_POOL_SIZE 的 order 向下到 0；单次分配块大小受 MAX_PAGE_CHUNKS（如 256）限制，避免块数过多。  
   每成功分配一块，记录其虚拟地址、物理地址、order 与页数到静态数组 page_chunks；全部成功后，将首块地址记为 g_shm_pool->physical_base（实际使用中可能以虚拟地址访问，依平台而定）。

2. **降级为 vmalloc**  
   若大块 alloc_pages 无法满足（如内存碎片导致连续物理页不足），则使用 vmalloc(SHM_POOL_SIZE) 分配一整块内核虚拟区；此时 physical_base 的语义可能为 0 或仅作标识，物理连续性不再保证，但 Subslot 仍按固定大小划分，通过偏移计算“逻辑”物理地址供 mapping 使用。

实现中通过 num_chunks 区分两种策略：num_chunks>0 表示使用 page_chunks 释放；否则在 cleanup 时 vfree physical_base。这样在多数服务器环境下可优先获得连续物理内存，在嵌入式或内存紧张环境下仍能降级运行。

### 4.2.3 Subslot 与 Bitmap

Subslot 数量为 `num_sublots = SHM_POOL_SIZE / SHM_DEFAULT_SUBSLOT_SIZE`。Bitmap 长度为 BITS_TO_LONGS(num_sublots)，每位对应一个 Subslot；alloc_contiguous_sublots 在 bitmap 中寻找连续 count 个 0 位并置 1，返回起始下标；free_contiguous_sublots 将对应位清 0。get_subslot_physical_addr(subslot_id) 根据 subslot_id 与 Subslot 大小计算相对 SMR 的偏移，再结合 g_shm_pool->physical_base（或 page_chunks 的物理基址）得到物理地址；若使用 vmalloc 路径，则返回的是内核虚拟地址，供 mapping 建立页表时使用。

### 4.2.4 SVMA 预留与 Slot 区间

在 shm_pool_init 中，除 SMR 外还会执行：  
- `g_shm_pool->svma_base = vmalloc(SHM_SVMA_ALLOC_SIZE)`  
- `g_shm_pool->svma_size = SHM_SVMA_ALLOC_SIZE`  
- 分配 svma_bitmap（按 SHM_MAX_SLOTS 或 SHM_SVMA_NUM_SLOTS 计算），用于记录哪些 Slot 占用了 SVMA 区间。

每个 Slot 在 SVMA 内占据的区间为 [svma_base + slot_id * slot_size, svma_base + (slot_id+1) * slot_size)，其中 slot_size = SHM_DEFAULT_SLOT_SUBSLOTS * SHM_DEFAULT_SUBSLOT_SIZE。Slot 的分配与释放（即 SVMA 区间的占用）在 shm_mapping 与 shm_api 中通过 shm_alloc_slot_svma(slot_id) / shm_free_slot_svma(slot_id) 与 pool 的 svma_bitmap 配合完成。

## 4.3 地址映射模块（shm_mapping）

### 4.3.1 职责与数据结构

地址映射模块实现“物理 Subslot 地址 → SVMA 内虚拟地址”的随机化映射，并维护双向查询，供缺页或后续 RedZone 扩展使用。核心数据结构包括：

- **struct shm_addr_mapping**  
  物理地址、虚拟地址、slot_id、subslot_idx，按物理地址组织在红黑树 physical_to_virtual_tree 中。

- **struct shm_addr_reverse_mapping**  
  虚拟地址、物理地址、slot_id、subslot_idx，按虚拟地址组织在 virtual_to_physical_tree 中。

两棵树由 mapping_lock 保护，保证插入、删除与查找的原子性。

### 4.3.2 稀疏虚拟地址计算

将物理页映射到 SVMA 时，需确定“映射到哪个 Slot 的哪个合法 Subslot 位置”。当前主路径在 shm_api 的 REQUEST_SLOT 流程中，对每个物理 Subslot 调用 `shm_map_physical_to_virtual_at(phys_addr, seed, slot_id, subslot_idx)`，即已确定 slot_id 与 subslot_idx（按顺序 0..num_sublots-1）。mapping 模块内的 `calculate_sparse_virtual_addr(physical_addr, seed, slot_id, subslot_idx)` 根据 slot 在 SVMA 的基址、subslot_idx 与 subslot_size 计算该 Subslot 在 SVMA 内的虚拟地址，并可加入基于 seed 与哈希的小范围随机偏移，使同一 Slot 内不同 Subslot 的虚拟地址在段内非连续，增强随机化效果。计算公式形如：  
`virtual_addr = slot_svma_base + subslot_idx * subslot_size + (hash % (subslot_size/16))`  
其中 hash 由 physical_addr、seed、slot_id、subslot_idx 混合得到，保证可复现且分布均匀。

### 4.3.3 映射的建立与解除

- **建立映射**  
  `shm_map_physical_to_virtual_at` 在计算得到 virtual_addr 后，调用 insert_physical_mapping 与 insert_virtual_mapping 将 (physical_addr, virtual_addr, slot_id, subslot_idx) 分别插入两棵红黑树。

- **解除映射**  
  `shm_unmap_physical(physical_addr)` 在 physical_to_virtual_tree 中查找 physical_addr，得到 virtual_addr 与 slot/subslot_idx，再从 virtual_to_physical_tree 中删除对应节点，并释放两个节点结构。

### 4.3.4 SVMA 段管理

`shm_alloc_slot_svma(slot_id)` 在 pool 的 svma_bitmap 中标记 slot_id 已占用，并返回该 Slot 在 SVMA 的基址（用于填写 slot->base_addr）。`shm_free_slot_svma(slot_id)` 在释放该 Slot 所有物理映射后，清除 svma_bitmap 对应位。这样 SVMA 的区间与 Slot 一一对应，不会重叠，便于管理和后续按 Slot 做 RedZone 或权限划分。

## 4.4 访问控制模块（shm_access_control）

### 4.4.1 进程–Slot 权限表示

每个 Slot 持有一棵红黑树 process_tree，节点类型为 struct shm_process_access，包含 pid、slot_id、seed。同一 Slot 下按 pid 排序，保证查找与插入为 O(log N)。  
- **注册**  
  `shm_register_seed(sbase, sseed, pid)` 通过 sbase/sseed 找到对应 Slot（在 shm_api 中通过 find_slot_by_base_seed 实现），然后在该 Slot 的 process_tree 中插入或更新 (pid, slot_id, seed)。若 pid 为 0，则使用 current->pid。  
- **注销**  
  `shm_unregister_seed(sbase, sseed, pid)` 在对应 Slot 的 process_tree 中删除该 pid 的节点。  
- **校验**  
  `shm_check_access(sbase, sseed, pid)` 在找到 Slot 后，在 process_tree 中查找 pid；若存在且节点中的 seed 与 sseed 一致则返回该 seed（非 0），否则返回 0 表示无权限。

### 4.4.2 与 GET_SUBSLOT_ADDR 的集成

在 shm_api 的 `shm_get_subslot_addr(sbase, sseed, idx)` 中，在根据 sbase/sseed 找到 Slot 后，先调用 `shm_check_access(sbase, sseed, current->pid)`；若返回 0，则直接返回 NULL，不暴露任何地址信息。仅当返回非 0 且与 sseed 一致时，才继续检查 idx 是否在合法索引集合内、是否已在 subslot_bitmap 中分配，最后计算并返回虚拟地址。这样，未注册进程无法通过猜测 sbase/sseed 或 idx 获得有效地址，实现显式授权与最小权限。

### 4.4.3 Slot 释放时的清理

当 RELEASE_SLOT 被调用时，在回收 Slot 的物理与 SVMA 资源之前，需调用 `shm_cleanup_slot_access(slot)`，遍历该 Slot 的 process_tree 并释放所有节点，避免悬空指针与资源泄漏。该函数在 shm_access_control 中实现，由 shm_api 的 release 路径调用。

## 4.5 Slot/Subslot API 与合法索引（shm_api）

### 4.5.1 REQUEST_SLOT 流程

`shm_request_slot(token, subslot_size, info)` 的主要步骤为：

1. **查找或分配 Slot**  
   若 token 已在 token_tree 中存在，则直接返回对应 Slot 的 info；否则在 Slot 数组中找一个 refcount==0 的 slot_id。

2. **分配物理 Subslot**  
   调用 alloc_contiguous_sublots(num_sublots)，得到 physical_subslot_base；若失败则返回 -ENOSPC。

3. **生成 Seed 与合法索引**  
   调用 get_random_bytes 生成 64 位 seed；调用 generate_valid_indices(slot) 根据 seed 与 num_sublots 计算 num_valid_sublots 与 valid_indices/valid_bitmap（如 20% 比例、最少 2 个合法索引），保证合法集合确定且可复现。

4. **分配 SVMA 区间**  
   调用 shm_alloc_slot_svma(slot_id)，得到 slot->base_addr（SVMA 内基址）。

5. **建立物理到虚拟映射**  
   对每个 subslot_idx in [0, num_sublots-1]，取物理地址 get_subslot_physical_addr(physical_subslot_base + i)，调用 shm_map_physical_to_virtual_at(phys, seed, slot_id, i)，将物理页映射到该 Slot 在 SVMA 内对应位置（含随机偏移）。

6. **初始化元数据块**  
   init_slot_metadata(slot) 分配 subslot_bitmap（存于内核），并将 idx=0 标记为已使用；元数据块逻辑上对应 slot->base_addr 起的一段，用户态通过 GET_SUBSLOT_ADDR(sbase, sseed, 0) 访问。

7. **建立 Token 映射**  
   insert_token_slot(token, slot_id)，供后续同 token 申请直接返回。

8. **填写 info 并返回**  
   info 中写入 sbase=slot->base_addr, sseed=slot->seed, idx=slot_id, subslot_size, num_sublots。

其中，合法索引生成采用“哈希+冲突避免”：对每个合法槽位，用 seed 与索引混合做哈希得到 [0, num_sublots-1] 内的下标，若重复则线性探测或重试，最终得到 num_valid_sublots 个不重复的合法 idx，并设置 valid_bitmap。这样 GET_SUBSLOT_ADDR 时仅当 idx 在 valid_bitmap 内才返回地址，否则返回 NULL，实现稀疏访问。

### 4.5.2 GET_SUBSLOT_ADDR 与权限、合法索引校验

`shm_get_subslot_addr(sbase, sseed, idx)` 的步骤为：  
（1）find_slot_by_base_seed(sbase, sseed) 找到 Slot；  
（2）shm_check_access(sbase, sseed, current->pid) 校验权限；  
（3）检查 idx < num_sublots 且 subslot_bitmap 有效；  
（4）is_valid_subslot(slot, idx) 检查 idx 在 valid_bitmap 中；  
（5）返回 (void *)(slot->base_addr + idx * subslot_size)。  
所有校验失败均返回 NULL，不区分“无权限”与“非法索引”，避免信息泄露。

### 4.5.3 RELEASE_SUBSLOT 与 RELEASE_SLOT

RELEASE_SUBSLOT 仅清除 subslot_bitmap 中 idx 对应的位，不调用 free_contiguous_sublots，实现 Lazy 释放；idx=0 禁止释放。  
RELEASE_SLOT 则：解除该 Slot 所有物理到虚拟的映射（遍历 subslot 列表或 mapping 树，调用 shm_unmap_physical）；free_contiguous_sublots(physical_subslot_base, num_sublots)；shm_cleanup_slot_access(slot)；shm_free_slot_svma(slot_id)；remove_token_slot(token)；清理 valid_indices/valid_bitmap 与 subslot_bitmap；将 refcount 置 0 并将 Slot 放入空闲队列。这样 Slot 可被后续 REQUEST_SLOT 复用。

### 4.5.4 EXTEND_SLOT

EXTEND_SLOT(sbase, sseed, new_info) 根据 sbase/sseed 找到原 Slot，使用同一 token 申请新 Slot（与 REQUEST_SLOT 逻辑类似，但 token 从原 Slot 读取）；将新 Slot 的信息写入 new_info。新 Slot 的 subslot_size 与原 Slot 一致，由调用方或内部记录保证。

## 4.6 字符设备与 IOCTL（shm_device）

### 4.6.1 设备注册与文件操作

模块初始化时注册主设备号与字符设备，创建设备类与设备节点（如 /dev/shm_isolation）。file_operations 中实现 open、release 与 unlocked_ioctl（或 compat_ioctl）；open/release 仅做计数或日志，不分配资源。  
IOCTL 命令与第三章给出的用户态结构一致：REQUEST_SLOT 从用户空间拷贝 token 与 subslot_size，调用 shm_request_slot，再将 info 拷贝回用户空间；GET_SUBSLOT_ADDR 拷贝 shm_subslot_req，调用 shm_get_subslot_addr，成功时将 addr 写回；REGISTER_SEED/UNREGISTER_SEED 拷贝 sbase、sseed、pid（0 表示 current->pid），调用对应 API；RELEASE_SUBSLOT、RELEASE_SLOT、EXTEND_SLOT 同理。所有 copy_from_user/copy_to_user 失败均返回 -EFAULT。

### 4.6.2 并发与锁

设备层本身不维护额外锁；并发安全由内核 API 内部保证（pool_lock、Slot 锁、mapping_lock 等）。多进程同时打开设备、同时请求不同 Slot 或同一 Slot 的不同 Subslot 均可并行；同一 Slot 的元数据更新（如 bitmap、process_tree）由 Slot 的 rwsem 或相应锁保护。

## 4.6 缺页处理与 RedZone（shm_fault）

### 4.6.1 职责与接口

缺页与 RedZone 模块为通过设备 mmap 映射的 Slot 提供按需建映射与越界拦截：当用户态访问 Slot 内尚未建立页表映射的地址时，内核会调用该 VMA 绑定的 `vm_ops->fault`（即 `shm_fault`）。若访问偏移落在合法区，则从 SVMA 取得对应物理页并调用 `vm_insert_page` 插入当前进程页表；若落在 RedZone 内，则返回 `VM_FAULT_SIGSEGV`，进程收到 SIGSEGV，从而在 MMU 层拦截越界访问。

对外接口包括：`shm_mmap_slot_ctx(ctx, slot_id)` 在 mmap 时根据 slot_id 填充上下文并校验当前进程对该 Slot 的访问权限（内部调用 shm_check_access），供设备 mmap 使用；`shm_slot_mmap_size()` 返回单个 Slot 的 mmap 大小（与 SVMA 中单 Slot 逻辑大小一致）；`shm_get_vm_ops()` 返回包含 `.fault = shm_fault` 与 `.close = shm_vm_close` 的 vm_operations_struct，设备在建立 VMA 时挂载到 vma->vm_ops。

### 4.6.2 RedZone 判定与 fault 流程

Slot 的逻辑大小由 `SHM_SLOT_SIZE_BYTES`（即 `SHM_DEFAULT_SLOT_SUBSLOTS * SHM_DEFAULT_SUBSLOT_SIZE`）界定。RedZone 为 Slot 末尾 `SHM_REDZONE_SIZE`（2KB）字节：即当 `offset_in_slot >= SHM_SLOT_SIZE_BYTES - SHM_REDZONE_SIZE` 时视为落在 RedZone。`shm_fault` 中根据 fault 地址相对 VMA 起始的偏移得到 `offset_in_slot`，若 `offset_in_slot >= SHM_SLOT_SIZE_BYTES` 或落在 RedZone 区间，则直接返回 `VM_FAULT_SIGSEGV`；否则根据 ctx 中的 slot_id 找到对应 Slot，用 `slot->base_addr + offset_in_slot` 得到 SVMA 内核虚拟地址，经 `vmalloc_to_page` 取得 struct page，再以 `vm_insert_page(vma, fault_address, page)` 插入页表并返回 `VM_FAULT_NOPAGE`（或 0，依内核版本）。VMA 的 vm_private_data 指向 mmap 时分配的 `shm_mmap_ctx`，在 vm_close 时释放。

### 4.6.3 与设备 mmap 的配合

设备在 `shm_mmap` 中根据文件偏移计算 slot_id（如 `offset / slot_size`），分配 `shm_mmap_ctx` 并调用 `shm_mmap_slot_ctx(ctx, slot_id)` 做权限校验与上下文填充；将 ctx 赋给 vma->vm_private_data，vma->vm_ops 设为 `shm_get_vm_ops()`，映射长度为 `shm_slot_mmap_size()`。此后该 VMA 上发生的缺页均由 `shm_fault` 处理，实现合法区按需映射与 RedZone 拒绝。用户态测试程序 `test_redzone_mmap.c` 及脚本 `test_redzone.sh` 验证：mmap 后对合法区读写成功，对 Slot 末尾 RedZone 区访问触发 SIGSEGV。

## 4.7 用户态接口与测试

### 4.7.1 用户态调用方式与 mmap

用户态需包含与内核一致的 IOCTL 命令码与结构体定义（如 shm_slot_info、shm_subslot_req、shm_seed_register 等），打开 /dev/shm_isolation 后按第三章流程调用 ioctl。注意 REQUEST_SLOT 的入参在不同实现中可能为“单独传 token 与 subslot_size”或“通过共用结构传递”，当前实现中可从文档或 test_api.c 确认：若为共用缓冲区，则先写入 token 与 subslot_size，ioctl 返回后同一缓冲区被填充为 shm_slot_info。  
GET_SUBSLOT_ADDR 返回的 addr 在“内核已将该 Slot 映射到当前进程地址空间”的假设下可直接使用。此外，用户态可在 REQUEST_SLOT 与 REGISTER_SEED 后对设备文件按偏移（如 `slot_id * slot_size`）调用 mmap，将整个 Slot 映射到进程地址空间，通过缺页按需建立页表；访问 Slot 末尾 RedZone 会触发 SIGSEGV。测试程序 test_api.c 演示 IOCTL 完整序列；test_redzone_mmap.c 与 test_redzone.sh 演示 mmap 及 RedZone 越界触发 SIGSEGV 的验证。

### 4.7.2 测试与验证要点

功能测试包括：单进程申请与访问、多进程共享同一 Slot、REGISTER_SEED 前后 GET_SUBSLOT_ADDR 的权限差异、非法 idx 与未注册进程返回 NULL/错误、RELEASE_SLOT 后原 sbase/sseed 失效等。性能测试可基于 RDTSC 测量 REQUEST_SLOT、GET_SUBSLOT_ADDR 的延迟，与 System V/POSIX 等传统共享内存机制对比。隔离性验证：RedZone 与缺页 Hook 已实现，test_redzone_mmap 验证合法区可访问、访问 Slot 末尾 RedZone 会触发 SIGSEGV。

## 4.8 本章小结

本章按模块给出了系统的具体实现要点：内存池的 SMR 分配策略、Subslot bitmap 与 SVMA 预留；地址映射的稀疏虚拟地址计算、双向红黑树与 SVMA 段管理；访问控制的 process_tree 与 GET_SUBSLOT_ADDR 的权限校验；Slot API 的 REQUEST_SLOT 全流程、合法索引生成与 RELEASE/EXTEND 行为；缺页处理与 RedZone 的 fault 逻辑及设备 mmap 支持；字符设备与 IOCTL 的对接及用户态使用方式。各模块与第三章系统设计中的架构与接口一一对应，RedZone 与缺页 Hook 已在 MMU 层实现越界拦截，为后续实验与扩展提供实现基础。
