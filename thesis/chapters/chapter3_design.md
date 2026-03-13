# 第三章 系统设计

本章阐述高性能细粒度强隔离共享内存系统的设计目标、整体架构、核心概念与对外接口。首先明确系统要解决的关键问题与设计原则，给出整体架构与各子模块职责；然后形式化 Slot/Subslot、SVMA、地址随机化与访问控制等核心概念；在此基础上详细定义对外接口、核心数据结构与典型使用流程，为第四章具体实现奠定基础。

## 3.1 设计目标与问题分析

### 3.1.1 问题背景

在高性能计算、实时数据处理与多进程协作场景中，共享内存因其零拷贝、低延迟的特性成为首选的进程间通信方式。然而，现有通用共享内存机制在以下方面存在不足：

第一，**细粒度管理能力不足**。System V 与 POSIX 共享内存均以“段”为单位进行创建与映射，最小管理粒度通常为页（如 4KB）。当应用需要频繁分配与释放小块共享对象（如数十字节至数 KB 的元数据或消息缓冲区）时，会产生大量内部碎片与 VMA 数量膨胀，进而带来内核红黑树与锁竞争的开销，影响扩展性。

第二，**安全隔离薄弱**。传统共享内存段一旦被某进程 attach，该进程即可访问段内全部内容，缺乏段内按对象或按进程的细粒度访问控制。同时，共享内存的虚拟地址布局往往可预测，便于攻击者实施定向越界或 Use-After-Free 等攻击，难以满足对机密性与完整性子集有要求的场景。

第三，**性能与安全难以兼顾**。若仅依赖系统调用（如 `mprotect`）频繁切换页表权限，会引入 TLB 刷新与内核路径开销；若采用硬件隔离（如 Intel MPK、SGX），则受限于硬件支持与 Key 数量，且部分方案（如 SGX）的调用边界开销较大，难以直接用于高频共享内存访问路径。

因此，本系统致力于在**不依赖特定硬件安全指令**的前提下，通过软件架构与内核态实现，同时达成**细粒度分配**、**强隔离**与**低延迟**三个目标。

### 3.1.2 设计目标

本系统的设计目标可归纳为以下四点：

1. **细粒度共享内存管理**  
   以固定大小的 Subslot（默认 2MB）为物理分配单元，在 Slot 内通过 bitmap 管理 Subslot 的分配与释放；用户态可在 Subslot 内部再施加自定义分配策略（如 jemalloc/tcmalloc 风格），从而在保持内核接口简洁的同时，支持从数 KB 到数 MB 的灵活粒度。

2. **强隔离与地址随机化**  
   为每个 Slot 引入随机 Seed（SSeed），将物理 Subslot 映射到“稀疏虚拟内存区域（SVMA）”中的合法位置；仅部分索引被选为“合法”，且合法集合由 Seed 与哈希算法确定，使同一 Slot 内不同 Subslot 的虚拟地址不可由攻击者简单推导。结合进程–Slot 权限与 Seed 注册机制，实现“仅授权进程可访问、且仅能通过合法索引访问”的强隔离。

3. **低延迟主路径**  
   主路径采用“REQUEST_SLOT → REGISTER_SEED → GET_SUBSLOT_ADDR”的 IOCTL 序列，分配阶段即完成物理分配、SVMA 映射与合法索引生成；访问时仅需一次 IOCTL 获取虚拟地址，后续访问为普通内存读写，无额外系统调用。设计上为快速路径（如单 Subslot 分配）预留优化空间，目标将单次分配/释放控制在数百 CPU cycles 量级（具体数值由实验章节给出）。

4. **可扩展与可维护的模块化架构**  
   内核实现按功能拆分为内存池管理、地址映射、访问控制、Slot/Subslot API、缺页与 RedZone 以及字符设备五类模块，接口清晰、职责单一；并已集成 RedZone 与缺页 Hook 等隔离机制，便于移植与后续扩展。

### 3.1.3 设计原则

- **最小权限与显式授权**  
  进程仅在对某 Slot 显式调用 REGISTER_SEED 并持有正确 (SBase, SSeed) 后，才能通过 GET_SUBSLOT_ADDR 获得该 Slot 内 Subslot 的虚拟地址；未注册进程无法获得合法地址，内核在 GET_SUBSLOT_ADDR 内统一做权限校验。

- **稀疏与确定性子集**  
  SVMA 内仅部分虚拟位置对应真实物理 Subslot（合法 Subslot），合法集合在 Slot 创建时由 Seed 与确定算法生成并固定，保证同一 Slot 在不同进程中看到的合法索引一致，同时使非法索引访问在接口层即被拒绝（返回 NULL），为后续在缺页层拦截非法访问预留空间。

## 3.2 整体架构

### 3.2.1 系统层次结构

系统在逻辑上分为三层：**用户态接口层**、**内核设备与 API 层**、**内核核心功能层**。

- **用户态接口层**  
  应用程序通过打开 `/dev/shm_isolation` 字符设备，使用一组 IOCTL 命令与内核交互；亦可使用兼容库对 IOCTL 进行封装，提供更友好的 C API。用户态负责 Token 的生成与进程间协商，以及 Slot 信息的传递（SBase、SSeed、Subslot 索引等）。

- **内核设备与 API 层**  
  字符设备驱动接收 IOCTL，解析命令与参数，调用内核 API（如 `shm_request_slot`、`shm_get_subslot_addr`、`shm_register_seed` 等），并将结果通过 `copy_to_user` 返回。该层不包含业务逻辑，仅做参数校验与数据拷贝。

- **内核核心功能层**  
  由以下模块组成：  
  - **内存池管理（shm_pool）**：预分配物理内存池（SMR），以 Subslot 为单位进行物理分配/释放与地址查询。  
  - **Slot/Subslot API（shm_api）**：实现 Slot 申请、Subslot 地址获取、Subslot 释放、Slot 释放与扩展，以及 Token–Slot 映射与合法索引生成。  
  - **地址映射（shm_mapping）**：维护物理地址与 SVMA 虚拟地址的双向映射，实现物理到虚拟的随机化映射与 SVMA 段管理。  
  - **访问控制（shm_access_control）**：维护进程–Slot–Seed 的权限关系，提供注册/注销与访问校验。  
  - **缺页与 RedZone（shm_fault）**：为通过 mmap 映射的 Slot 提供缺页处理（`vm_ops->fault`）；合法区间按需建立页表映射，Slot 末尾 RedZone 区间不建立映射，缺页时返回 SIGSEGV，从而在 MMU 层拦截越界访问。

各模块通过 `shm_core.h` 中的公共数据结构和函数声明协作，避免循环依赖，便于单元测试与替换。

### 3.2.2 数据流与典型流程

系统使用时的典型数据流如下：

1. **Slot 申请**  
   用户态携带 Token 与可选 Subslot 大小调用 REQUEST_SLOT；内核在内存池中分配连续物理 Subslot，为 Slot 分配 SVMA 区间并生成 Seed 与合法索引集合，将每个物理 Subslot 映射到该 Slot 在 SVMA 内的对应虚拟位置，最后建立 Token–Slot 映射并返回 (SBase, SSeed, Idx, subslot_size, num_sublots)。

2. **权限注册**  
   需要访问该 Slot 的进程（包括创建者）调用 REGISTER_SEED，传入 (SBase, SSeed) 与 PID；内核在对应 Slot 的 process_tree 中记录该进程及其 Seed，以便后续 GET_SUBSLOT_ADDR 校验。

3. **Subslot 地址获取**  
   用户态调用 GET_SUBSLOT_ADDR，传入 (SBase, SSeed, idx)。内核先校验当前进程是否已注册且 Seed 匹配，再校验 idx 是否属于该 Slot 的合法索引且已在 bitmap 中分配，全部通过后返回 Slot 在 SVMA 中的基址加上 idx 对应的偏移，即该 Subslot 的虚拟地址。用户态拿到地址后可直接读写内存。

4. **Subslot 释放与 Slot 释放**  
   RELEASE_SUBSLOT 仅在 bitmap 中标记对应 Subslot 为空闲（Lazy 释放）；RELEASE_SLOT 回收整个 Slot 的物理内存与 SVMA，解除 Token 映射，并将 Slot 重随机化后放入空闲队列供后续申请使用。

上述流程中，地址随机化体现在：物理 Subslot 与 SVMA 内“合法位置”的对应关系由 Seed 与哈希算法决定，且合法位置仅为全部虚拟位置的一个子集（如 20%），从而在接口层即限制可访问范围。此外，系统在 MMU 层通过 RedZone 与缺页 Hook 进一步加固：Slot 末尾一段（如 2KB）划为 RedZone，用户态通过 mmap 访问该区间时触发缺页，内核在缺页处理中拒绝建立映射并返回 SIGSEGV，实现越界访问的硬拦截。

## 3.3 核心概念与抽象

### 3.3.1 Slot 与 Subslot

- **Slot**  
  Slot 是共享内存的逻辑单元，与一个 Token 一一对应（同一 Token 多次申请返回同一 Slot 信息）。每个 Slot 拥有全局唯一的 Slot ID、随机 Seed（SSeed）、在 SVMA 中的基址（SBase）、以及固定大小的多个 Subslot。Slot 内维护 Subslot 使用 bitmap（第 0 个 Subslot 为元数据块）、合法索引数组/位图、以及已注册进程的红黑树。

- **Subslot**  
  Subslot 是物理分配与映射的最小单位，默认大小为 2MB，可在创建 Slot 时指定。每个 Slot 包含数目固定的 Subslot（如 20 个）；第 0 个用于元数据（bitmap 等），其余供用户数据使用。物理上，Subslot 对应内存池（SMR）中的连续页；虚拟上，每个已分配的 Subslot 映射到该 Slot 在 SVMA 内的一段合法虚拟区间，且该区间由 Seed 参与计算，实现稀疏化与随机化。

- **SBase 与 SSeed**  
  SBase 是 Slot 在 SVMA 中的虚拟基址，由内核在 REQUEST_SLOT 时分配并返回；SSeed 是 64 位随机数，用于生成合法索引集合与映射关系。用户态将 (SBase, SSeed) 作为该 Slot 的“句柄”在进程间传递；只有持有正确 (SBase, SSeed) 并完成 REGISTER_SEED 的进程才能通过 GET_SUBSLOT_ADDR 获得有效地址。

### 3.3.2 稀疏虚拟内存区域（SVMA）

SVMA 是一块在内核中通过 vmalloc 预留的虚拟地址空间，大小在实现上可取 512MB（可配置），并逻辑划分为若干 Slot 的区间。每个 Slot 在 SVMA 内占据一段连续虚拟地址，长度为 `num_sublots * subslot_size`；其中仅“合法”的 Subslot 位置被实际映射到物理页，非法位置不建立映射。每个 Slot 末尾还预留一段 **RedZone**（如 2KB）：该区间在用户态通过 mmap 可见但不对应任何物理页，缺页时由内核缺页 Hook 拒绝建立映射并返回 SIGSEGV，从而在虚拟空间上形成稀疏布局并在边界处实现越界拦截。

合法 Subslot 比例（如 20%）与具体索引由 `generate_valid_indices` 根据 Slot 的 Seed 与 num_sublots 计算，保证可复现且分布均匀。这样，攻击者即使获知 SBase，也无法通过简单线性推导得到其他 Subslot 的可用地址，必须同时掌握合法索引集合；而该集合由内核维护，不直接暴露给用户态，从而增强隔离性。

### 3.3.3 地址随机化策略

地址随机化体现在两个层面：

1. **Slot 级**  
   每个 Slot 拥有独立 Seed，Slot 在 SVMA 内的基址由全局分配顺序与 SVMA 布局决定，不同 Slot 的虚拟区间不重叠；同一物理 Subslot 在不同 Slot 中不会重复映射。

2. **Subslot 级**  
   合法索引通过 Seed 与哈希在 [0, num_sublots-1] 中选出 M 个（M 为合法数量），而非简单的 [0, M-1]；虚拟地址计算时还可加入小范围随机偏移（在实现中用于进一步打散），使同一 Slot 内各 Subslot 的虚拟地址在 SVMA 段内非连续、难预测。

上述策略在不依赖 ASLR 段级随机化的前提下，将随机化粒度下沉到 Slot/Subslot 级，与第二章所述的“软件定义强隔离”定位一致。

### 3.3.4 访问控制模型

访问控制采用“进程–Slot–Seed”三元关系：

- 内核为每个 Slot 维护一棵红黑树（process_tree），节点为 (pid, slot_id, seed)。
- REGISTER_SEED(sbase, sseed, pid) 在找到对应 Slot 后，向 process_tree 插入或更新该 pid 的 seed。
- GET_SUBSLOT_ADDR 内调用 `shm_check_access(sbase, sseed, current->pid)`：若该 pid 未注册或 seed 不匹配，返回 0（无权限），API 层据此返回 NULL 给用户态；否则继续校验 idx 与 bitmap，通过则返回虚拟地址。

因此，仅当进程同时满足“已注册该 Slot”且“提供的 SSeed 与内核记录一致”且“请求的 idx 为合法且已分配”时，才能获得有效地址，从而实现细粒度、显式授权的访问控制。

### 3.3.5 RedZone 与缺页 Hook

为在 MMU 层拦截对 Slot 末尾的越界访问，系统引入 **RedZone** 与 **缺页 Hook** 机制：

- **RedZone**  
  每个 Slot 在逻辑上预留末尾一段固定大小（如 2KB，由 `SHM_REDZONE_SIZE` 配置）为 RedZone。该区间仍落在 Slot 的 mmap 范围内，但不对应任何有效数据；用户态访问该区间时会发生缺页。

- **缺页 Hook**  
  设备支持按 Slot 的 mmap：用户态在 REQUEST_SLOT 与 REGISTER_SEED 后，可对设备文件以指定偏移（如 `slot_id * slot_size`）调用 mmap，将整个 Slot 映射到进程地址空间。该 VMA 绑定自定义的 `vm_ops->fault`。当进程访问 Slot 内尚未建立页表映射的地址时，内核调用该 fault 回调：若访问偏移落在 RedZone 内（即偏移 ≥ slot_size − SHM_REDZONE_SIZE），则返回 `VM_FAULT_SIGSEGV`，进程收到 SIGSEGV；若落在合法区，则根据偏移将对应 SVMA 中的物理页通过 `vm_insert_page` 插入当前进程页表，完成按需映射。  
  由此，合法区可正常读写，RedZone 区访问被硬性拒绝，无需在每次内存访问时做软件检查，既保证隔离又避免性能损失。

## 3.4 与现有机制的对比

与传统 System V / POSIX 共享内存相比，本系统在以下方面存在明显差异：

| 维度           | 传统共享内存           | 本系统                           |
|----------------|------------------------|----------------------------------|
| 管理粒度       | 段/页                  | Slot/Subslot（可配置，默认 2MB） |
| 段内隔离       | 无                     | 合法索引 + 进程–Slot 权限        |
| 越界/边界保护  | 无                     | RedZone + 缺页 Hook（Slot 末尾不可访问） |
| 地址可预测性   | 通常连续、可预测       | SVMA 内稀疏、Seed 参与随机化     |
| 权限模型       | 段级 attach 即全权访问 | 显式 REGISTER_SEED，按 Slot 授权 |
| 主接口         | shmget/shm_open + mmap | IOCTL（REQUEST_SLOT + GET_SUBSLOT_ADDR 等） |

与依赖硬件的能力（如 MPK、SGX）相比，本系统不依赖特定 CPU 特性，可移植性更好；隔离强度通过软件实现的随机化与权限校验达成，适合对延迟敏感、又需要强隔离的共享内存场景。

## 3.5 接口设计

### 3.5.1 接口概述

系统对外仅提供基于字符设备 IOCTL 的接口：用户态通过打开 `/dev/shm_isolation` 设备，首先使用 `SHM_IOC_REQUEST_SLOT` 申请 Slot，获得 (sbase, sseed, idx, subslot_size, num_sublots)；随后对需要访问该 Slot 的进程调用 `SHM_IOC_REGISTER_SEED` 注册 (sbase, sseed)；之后通过 `SHM_IOC_GET_SUBSLOT_ADDR` 传入 (sbase, sseed, idx) 获取第 idx 个 Subslot 的**虚拟地址**。地址随机化与访问权限在该流程中已完全集成。

接口按功能分为：**Slot 生命周期**（REQUEST_SLOT、RELEASE_SLOT、EXTEND_SLOT）；**Subslot 访问与释放**（GET_SUBSLOT_ADDR、RELEASE_SUBSLOT）；**权限管理**（REGISTER_SEED、UNREGISTER_SEED）。所有操作均通过同一设备文件 `/dev/shm_isolation` 的 IOCTL 完成。设备并支持 **mmap**：用户态可按 slot 以指定偏移映射整个 Slot 到进程地址空间，缺页时由内核缺页 Hook 按需建立合法区映射并对 RedZone 区返回 SIGSEGV，从而在保持 IOCTL 主流程的同时支持按页按需映射与越界拦截。

### 3.5.2 核心数据结构

以下结构在用户态与内核之间通过 IOCTL 传递，布局与对齐需保持一致。

**Slot 信息结构（struct shm_slot_info）**

```c
struct shm_slot_info {
    u64 sbase;          /* Slot 在 SVMA 中的基址（虚拟地址） */
    u64 sseed;          /* Slot 的随机化种子 */
    u32 idx;            /* Slot 索引（Slot ID） */
    u32 subslot_size;   /* 每个 Subslot 的大小（字节），通常为 2MB */
    u32 num_sublots;    /* 该 Slot 内 Subslot 总数 */
};
```

`sbase`、`sseed` 作为该 Slot 的句柄在后续所有接口中传入；`idx` 为内核 Slot 数组下标；`subslot_size`、`num_sublots` 便于用户态计算合法索引范围。

**IOCTL 请求与响应**：REQUEST_SLOT 输入 token 与 subslot_size，输出填满的 shm_slot_info；GET_SUBSLOT_ADDR 使用 struct shm_subslot_req（sbase、sseed、idx 为输入，addr 为输出）；RELEASE_SUBSLOT、RELEASE_SLOT 输入 sbase、sseed（及 idx）；EXTEND_SLOT 输入 sbase、sseed，输出 new_info；REGISTER_SEED/UNREGISTER_SEED 输入 sbase、sseed、pid（0 表示当前进程）。

内核内部核心结构（仅概要）：struct shm_slot 描述 Slot 的完整状态；struct shm_pool 为全局池；struct shm_process_access 为 process_tree 节点。用户态仅通过 sbase、sseed、idx 等不透明句柄与内核交互。

### 3.5.3 内核 API 语义概要

- **shm_request_slot(token, subslot_size, info)**：根据 token 申请或返回已有 Slot 信息；分配物理 Subslot、SVMA 区间、生成 Seed 与合法索引、建立映射、插入 Token 映射。
- **shm_get_subslot_addr(sbase, sseed, idx)**：校验权限与合法索引后，返回该 Subslot 的虚拟地址；失败返回 NULL。
- **shm_release_subslot / shm_release_slot**：前者 Lazy 清除 bitmap 位；后者回收整个 Slot 的物理与 SVMA、清理权限与 Token。
- **shm_extend_slot(sbase, sseed, new_info)**：申请与同一 token 关联的新 Slot，new_info 返回新 Slot 信息。
- **shm_register_seed / shm_unregister_seed**：在对应 Slot 的 process_tree 中注册或注销 pid 的访问权。

上述 API 的并发安全由内核内部锁保证；用户态通过 IOCTL 间接调用。

### 3.5.4 IOCTL 命令与用户态约定

设备魔数采用 `'S'`；命令包括 SHM_IOC_REQUEST_SLOT、SHM_IOC_GET_SUBSLOT_ADDR、SHM_IOC_RELEASE_SUBSLOT、SHM_IOC_RELEASE_SLOT、SHM_IOC_EXTEND_SLOT、SHM_IOC_REGISTER_SEED、SHM_IOC_UNREGISTER_SEED。设备节点路径为 `/dev/shm_isolation`，打开使用 O_RDWR。错误码：-ENODEV（设备/模块未就绪）、-EINVAL（参数无效或权限不足）、-ENOSPC（无可用 Slot）、-EFAULT（拷贝失败）。用户态应在每次 IOCTL 后检查返回值，并对 GET_SUBSLOT_ADDR 检查 addr 是否为 0。

### 3.5.5 典型使用流程

**单进程**：打开设备 → REQUEST_SLOT 得 info → REGISTER_SEED(sbase, sseed) → 对合法 idx 调用 GET_SUBSLOT_ADDR 获得 addr 并读写 → 不需时 RELEASE_SUBSLOT 或 RELEASE_SLOT → close(fd)。

**多进程**：创建者完成 REQUEST_SLOT 与 REGISTER_SEED 后，将 (sbase, sseed, num_sublots, subslot_size) 通过其他 IPC 告知他进程；他进程打开设备，用相同 (sbase, sseed) 调用 REGISTER_SEED，再对合法 idx 调用 GET_SUBSLOT_ADDR 访问。**Slot 扩展**：当前 Slot 用尽时调用 EXTEND_SLOT，用返回的 new_info 作为新 Slot；释放时按需先 RELEASE_SUBSLOT，再对每个 Slot 调用 RELEASE_SLOT。

### 3.5.6 元数据块与 Bitmap 约定

第 0 个 Subslot（idx=0）为元数据块，用户态通过 GET_SUBSLOT_ADDR(sbase, sseed, 0) 获取其地址；内核在该 Slot 内维护 subslot_bitmap（可存于内核），标记哪些 idx 已分配。RELEASE_SUBSLOT 不允许对 idx=0 调用；用户态对 idx≥1 的分配/释放应与 subslot_bitmap 语义一致（初始除 0 外未分配，Lazy 释放通过 RELEASE_SUBSLOT 通知内核）。

## 3.6 本章小结

本章给出了系统设计的完整内容：明确了设计目标与原则、五模块整体架构与典型数据流；形式化了 Slot/Subslot、SVMA、地址随机化、访问控制以及 RedZone 与缺页 Hook 等核心概念；与现有机制进行了对比；并详细定义了对外接口（基于 IOCTL 与 mmap）、核心数据结构、内核 API 语义、IOCTL 约定与典型使用流程。下一章将围绕上述设计，分模块介绍内核与用户态的具体实现。
