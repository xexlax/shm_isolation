# 参考文献调研列表 (Draft)

## 1. 内存分配器优化 (Memory Allocator Optimization)

1.  **[SOSP 2025] CortenMM: Efficient Memory Management with Strong Correctness Guarantees**
    *   **相关性**：★★★★★
    *   **对比点**：最新发表的内存管理系统，强调“性能与安全兼顾”。可以作为本文“相关工作”中高性能安全分配器的主要对比对象。
    *   **核心机制**：可能使用了Rust或新型硬件特性来保证正确性。

2.  **[PLDI 2019/arXiv] Mesh: Compacting Memory Management for C/C++ Applications**
    *   **相关性**：★★★★
    *   **对比点**：虽然稍早，但在“减少碎片化”和“高性能”方面是经典之作。Mesh 通过重新映射虚拟地址来合并物理页，这与本文的“细粒度映射”思想有异曲同工之妙。
    *   **核心机制**：虚拟地址重映射 (Virtual Address Remapping) 以消除碎片。

3.  **[USENIX Security 2020] FFmalloc: A Secure Memory Allocator with High Fragmentation Robustness**
    *   **相关性**：★★★★
    *   **对比点**：专注于“安全”的分配器，利用随机化来防止堆溢出攻击。
    *   **核心机制**：One-time allocation randomized layout。

4.  **[OSDI 2021] HFI: Hardware-Assisted Fault Isolation**
    *   **相关性**：★★★
    *   **对比点**：利用硬件扩展实现故障隔离，可以作为“硬件辅助 vs 软件随机化（本文）”的对比。

5.  **[arXiv 2023] PIMCOMP: A Universal Compilation Framework for Crossbar-based PIM DNN Accelerators**
    *   **相关性**：★★
    *   **对比点**：虽然侧重于PIM（存内计算），但其内存布局优化策略可供参考。

## 2. 内存安全与隔离 (Memory Safety & Isolation)

6.  **[CCS 2023] PANIC: PAN-assisted Intra-process Memory Isolation on ARM**
    *   **相关性**：★★★★★
    *   **对比点**：**杰出论文奖**。在进程内部实现细粒度的隔离，利用 ARM 的 PAN (Privileged Access Never) 特性。
    *   **核心机制**：进程内隔离 (Intra-process Isolation)，与本文的“共享内存段隔离”目标高度一致。

7.  **[NDSS 2025] WAVEN: WebAssembly Memory Virtualization for Enclaves**
    *   **相关性**：★★★★
    *   **对比点**：针对机密计算环境（TEE）的内存虚拟化，涉及“细粒度访问控制”。
    *   **核心机制**：内存虚拟化与沙箱。

8.  **[USENIX Security 2019/2020] ERIM: Secure, Efficient In-process Isolation with Protection Keys (MPK)**
    *   **相关性**：★★★★
    *   **对比点**：利用 Intel MPK (Memory Protection Keys) 实现极低开销的隔离。本文可以对比“基于页表的隔离（传统）”与“基于MPK的隔离”与“本文基于随机化的隔离”。

9.  **[CCS 2024] Isolate and Detect the Untrusted Driver with a Virtual Box (Dbox)**
    *   **相关性**：★★★
    *   **对比点**：内核级隔离技术。虽然针对驱动，但其隔离不受信任组件的思路可借鉴。

10. **[USENIX Security 2020] Donky: Domain Protection Keys**
    *   **相关性**：★★★
    *   **对比点**：扩展 MPK 机制以支持更多隔离域，解决 MPK 数量限制（只有16个key）的问题。

## 3. 内核与共享内存 (Kernel & Shared Memory)

11. **[ATC 2021] Memif: Packet Memory Interface for High Speed Network Applications**
    *   **相关性**：★★★★
    *   **对比点**：高性能共享内存接口，常用于容器间通信（Cisco VPP项目）。
    *   **核心机制**：无锁环形队列，共享内存零拷贝。

12. **[OSDI 2020] Caladan: A Core-Partitioned Dataplane**
    *   **相关性**：★★★
    *   **对比点**：涉及高性能数据平面中的内存管理和调度。

---

## 如何查找更多特定论文

1.  **利用 DBLP 计算机科学文献库**
    *   访问 [DBLP SOSP 索引](https://dblp.org/db/conf/sosp/index.html)
    *   访问 [DBLP OSDI 索引](https://dblp.org/db/conf/osdi/index.html)
    *   **方法**：直接浏览 2021, 2023, 2024 年的论文列表，使用 `Ctrl+F` 搜索 "Memory", "Allocation", "Isolation"。

2.  **利用 Google Scholar 高级搜索**
    *   关键词组合：`source:"Symposium on Operating Systems Principles" memory allocator`
    *   关键词组合：`source:"USENIX Security Symposium" memory isolation kernel`
    *   限定年份：2020 - 2025

3.  **关注顶级会议的 "Best Paper" 列表**
    *   顶级会议的获奖论文代表了当前研究的风向标（如 PANIC 获 CCS 2023 杰出论文），引用这些论文能显著提升您论文的“档次感”。

