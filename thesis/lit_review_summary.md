# 文献阅读总结与对比 (Literature Review Summary)

本文档总结了相关工作（Mesh, FFmalloc, PANIC, CortenMM 等）的核心内容，并对比了它们与本项目的异同，为论文第二章（研究背景）提供素材。

## 1. 内存分配器优化类

### 1.1 Mesh: Compacting Memory Management (PLDI 2019)
*   **核心思想**：
    *   针对 C/C++ 这种无垃圾回收（Unmanaged）语言的内存碎片问题。
    *   提出 "Meshing" 技术：找到两个内容互不重叠的虚拟页，将它们映射到同一个物理页上（物理合并，虚拟地址不变），从而释放物理内存。
    *   **随机化分配**：使用 Randomized Allocation (Shuffle Vector) 使得页内对象分布随机化，增加 Meshing 成功的概率。
*   **与本项目的关系**：
    *   **相似点**：都使用了“随机化”来辅助内存管理（Mesh 用于减少碎片，本项目用于安全隔离）。
    *   **对比点**：Mesh 关注的是**空间利用率**（减少碎片），本项目关注的是**安全性**（隔离与防越界）。
    *   **借鉴意义**：Mesh 的 `Shuffle Vector` 设计非常高效（无锁、紧凑），本项目的分配器（Allocator）在设计 FreeList 时可以参考其随机化思路，防止堆风水攻击。

### 1.2 CortenMM: Efficient Memory Management (SOSP 2025)
*   **核心思想**：
    *   **单层抽象 (Single-Level Abstraction)**：消除传统 OS 中 VMA（软件层）与页表（硬件层）的双重抽象，直接操作页表，减少锁竞争。
    *   **事务接口 (Transactional Interface)**：通过原子事务操作 MMU，简化并发控制。
    *   **形式化验证**：验证了并发控制的正确性。
*   **与本项目的关系**：
    *   **对比点**：CortenMM 证明了“极简设计”可以带来高性能。本项目的“共享内存池（SMR）”直接预分配物理内存并绕过复杂的 VMA 链表操作，某种程度上也是一种“去抽象化”的高性能设计。
    *   **性能标杆**：CortenMM 展示了现代内核级内存管理的极致性能，本项目 < 300 cycles 的目标可以引用其作为性能基准的上下文。

### 1.3 FFmalloc: Secure Memory Allocator (USENIX Security 2020)
*   **核心思想**：
    *   **一次性分配 (One-Time Allocation, OTA)**：每个对象分配在唯一的虚拟地址，永不重用地址，从而彻底杜绝 Use-After-Free (UAF) 攻击。
    *   **性能优化**：通过 Batch Mapping/Unmapping 和 Allocator Fusion（大对象连续分配 + 小对象 Binning）来缓解 OTA 带来的 VMA 爆炸和系统调用开销。
*   **与本项目的关系**：
    *   **强相关**：FFmalloc 展示了如何通过“牺牲部分空间（不重用）换取安全性”。
    *   **对比点**：本项目是“细粒度共享内存”，FFmalloc 是“通用安全分配器”。本项目的“随机化映射”思想与 OTA 类似，都是通过地址空间的稀疏化来提高攻击难度。
    *   **实验对比**：FFmalloc 的 overhead 极低（CPU < 5%），这是本项目性能评估的重要参考基准。

---

## 2. 内存隔离与安全类

### 2.1 PANIC: PAN-assisted Intra-process Memory Isolation (CCS 2023)
*   **核心思想**：
    *   **进程内隔离 (Intra-process Isolation)**：在一个进程内部划分“敏感区域”和“普通区域”。
    *   **硬件辅助**：利用 ARM 的 **PAN (Privileged Access Never)** 特性。将敏感数据放在 User Space，代码运行在 Kernel Mode（EL1）。普通指令（Kernel Mode）受 PAN 限制无法访问 User 数据，只有特殊的 LSU (Load/Store Unprivileged) 指令才能访问。
*   **与本项目的关系**：
    *   **强对比**：PANIC 是典型的**硬件辅助强隔离**，本项目是**软件定义强隔离**（通过页表权限 + 随机化）。
    *   **优劣势**：
        *   PANIC 依赖特定硬件（ARM v8.1+），移植性差，但性能损耗极低（硬件强制）。
        *   本项目（基于内核模块 + 页表）通用性更好（x86/ARM 均可），但可能涉及更复杂的 TLB/PageFault 处理。
    *   **引用策略**：在“相关工作”中引用 PANIC 作为“基于硬件特性的隔离”代表，以此引出本项目“通用性更好、基于内核机制的隔离”的独特价值。

### 2.2 HybCache: Hybrid Side-Channel-Resilient Caches (arXiv 2019)
*   **核心思想**：
    *   针对 TEE (如 SGX) 的侧信道攻击，提出混合缓存架构，选择性地开启/关闭缓存隔离。
*   **与本项目的关系**：
    *   **侧信道防御**：本项目的“随机化映射”天然具有抗侧信道特性（攻击者难以猜测地址）。可以引用 HybCache 说明传统隔离在侧信道面前的脆弱性，从而凸显随机化的必要性。

---

## 3. 总结与论文撰写建议

### 用于第二章（研究背景）的叙述逻辑：

1.  **内存分配器的演进**：
    *   从传统的 `dlmalloc`/`jemalloc`（只关注性能） $\rightarrow$ 到 `Mesh`（关注空间效率/碎片整理） $\rightarrow$ 再到 `FFmalloc`（关注安全性/防 UAF）。
    *   *引出本项目*：我们需要一个既像 `jemalloc` 一样快，又像 `FFmalloc` 一样安全的分配器，专门用于**共享内存**场景。

2.  **内存隔离技术的发展**：
    *   传统页表隔离（开销大，粒度粗）。
    *   硬件辅助隔离（`PANIC` 利用 ARM PAN, `MPK` 利用 Intel PKU）：性能好但受限于硬件特性。
    *   *引出本项目*：提出一种基于软件（内核模块）、通用的、细粒度的隔离方案，结合**随机化 (ASLR思想)** 来增强安全性，不依赖特定硬件指令。

### 可引用的对比点 (Comparison Points)：
*   **性能**：本项目目标 < 300 cycles。对比 `FFmalloc` (batching 优化) 和 `Mesh` (无锁 shuffle vector)。
*   **安全性**：本项目利用 "Randomized Mapping" + "Subslot Isolation"。对比 `PANIC` (硬件隔离) 和 `FFmalloc` (OTA)。
*   **粒度**：本项目支持 64B - 1GB。对比传统 `mmap` (4KB page granularity) 的局限性。

