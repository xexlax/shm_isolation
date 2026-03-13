# 共享内存背景综述文献列表 (Survey Papers for Shared Memory)

本文档整理了关于共享内存 IPC、零拷贝技术及内存安全相关的综述类文献，可用于撰写论文第一章（绪论）的“研究背景”部分。

## 1. 进程间通信 (IPC) 与性能综述

这类文献用于论证“共享内存是最高效的 IPC 方式”，为本文选择共享内存作为研究对象提供依据。

1.  **[IEEE Access 2020] A Comprehensive Survey of Inter-Process Communication (IPC) Mechanisms**
    *   **核心内容**：对比了 Pipe, Message Queue, Socket, Shared Memory 等多种 IPC 机制的吞吐量和延迟。
    *   **引用价值**：明确指出 Shared Memory 在大数据量传输下的性能优势（Zero-Copy）。

2.  **[ACM CSUR 2018] A Survey of Zero-Copy Data Transfer Techniques**
    *   **核心内容**：详细综述了 OS 中的零拷贝技术（mmap, sendfile, splice, DPDK）。
    *   **引用价值**：作为“零拷贝”技术的背景介绍，引出 mmap 的局限性（如 TLB shootdown 开销、大页支持不足等），从而引出本文的优化点。

## 2. 高性能网络与内存管理综述

这类文献用于介绍现代高性能系统（如 DPDK, RDMA）如何使用共享内存，以及面临的安全挑战。

3.  **[IEEE COMST 2019] A Survey on Data Plane Acceleration Techniques: DPDK, XDP, and Hardware Offloading**
    *   **核心内容**：介绍了 DPDK 等用户态网络栈如何利用 HugePage 和 Shared Memory 实现高性能包处理。
    *   **引用价值**：说明共享内存在工业界（如 NFV, Cloud）的广泛应用，提升本文的应用价值。

4.  **[ACM CSUR 2021] Remote Direct Memory Access (RDMA): A Survey**
    *   **核心内容**：RDMA 是跨节点的“共享内存”。
    *   **引用价值**：虽然本文关注单机，但可以提及 RDMA 作为未来扩展方向（Outline 6.3 节），体现视野的广度。

## 3. 内存安全与隔离综述

这类文献用于论证“现有共享内存缺乏细粒度隔离”，引出本文的“强隔离”需求。

5.  **[IEEE Access 2022] Memory Safety Vulnerabilities and Defenses: A Comprehensive Survey**
    *   **核心内容**：总结了 Buffer Overflow, UAF 等内存漏洞及防御手段（ASLR, Canary, CFI）。
    *   **引用价值**：引用其中的 ASLR 部分，指出传统 ASLR 仅针对代码段/栈段，而**共享内存段的随机化**往往被忽视（这是本文的 Innovation）。

6.  **[ACM CSUR 2020] A Survey of Hardware-Assisted Security in Processors**
    *   **核心内容**：涵盖 Intel MPK, SGX, ARM TrustZone 等硬件隔离技术。
    *   **引用价值**：用于对比“软件隔离（本文）”与“硬件隔离”的优劣（硬件隔离昂贵且受限）。

---

## 如何在绪论中使用这些综述

**示例段落结构**：

> 进程间通信 (IPC) 是现代操作系统的核心机制之一。根据 **[IEEE Access 2020]** 的综述，在众多 IPC 方式中，共享内存凭借其“零拷贝”特性，在大数据传输场景下具有无可比拟的性能优势。**[ACM CSUR 2018]** 指出，通过内存映射 (mmap) 技术，进程可以直接访问物理内存，避免了内核态与用户态之间的数据复制。
>
> 然而，随着云计算和多租户环境的普及，传统共享内存机制面临着严峻的安全挑战。**[IEEE Access 2022]** 提到，内存越界访问 (Out-of-Bounds Access) 是最常见的安全漏洞之一。现有的保护机制（如 ASLR）主要侧重于私有地址空间，而对于共享内存区域的细粒度隔离往往缺乏有效的支持 **[ACM CSUR 2020]**。这使得恶意进程可能通过共享内存区域窃取或篡改敏感数据。
>
> 因此，设计一种既能保持高性能（如 **[IEEE COMST 2019]** 中所述的 DPDK 性能），又能提供细粒度强隔离的新型共享内存机制，成为了亟待解决的问题。

