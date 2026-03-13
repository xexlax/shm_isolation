# 内存隔离技术综述

本文档总结了内存隔离技术的研究现状，重点分析了 ASLR 和硬件辅助隔离（Hardware-Assisted Isolation）的优缺点。这部分内容可用于完善论文第二章的背景介绍，与本文提出的“细粒度强隔离”机制形成对比。

## 1. 地址空间布局随机化 (ASLR)

**概述**：
ASLR (Address Space Layout Randomization) 是一种操作系统安全机制，通过在程序加载时随机化关键数据区（如堆、栈、共享库基址）的内存位置，使攻击者难以预测目标地址，从而防御缓冲区溢出 (Buffer Overflow) 和 ROP (Return-Oriented Programming) 攻击。

**优点**：
*   **低开销 (Low Overhead)**：作为操作系统原生支持的功能，ASLR 通常在加载时一次性完成，运行时的性能损耗极低。
*   **透明性 (Transparency)**：应用程序无需修改代码或重新编译即可享受保护，兼容性好。
*   **广泛部署**：现代主流 OS（Linux, Windows, macOS, Android）均默认开启。

**缺点**：
*   **粒度粗 (Coarse Granularity)**：传统 ASLR 通常以“模块”或“段”为单位（如整个堆的基址随机），缺乏对**对象级**或**页级**的细粒度随机化支持。攻击者一旦泄露了一个基址，整个区域的布局就可能被推导出来（De-randomization）。
*   **熵有限 (Limited Entropy)**：在 32 位系统或某些实现中，随机化的位数有限，容易被暴力破解。
*   **侧信道攻击脆弱性 (Vulnerability to Side-Channels)**：如 Branch Prediction Analysis 等微架构侧信道攻击可以绕过 ASLR 探测内存布局。

**本文的改进**：
本文提出的共享内存随机化映射机制，将随机化粒度下沉到 **Slot/Subslot** 级别，即使攻击者泄露了一个 Slot 的地址，也无法推导其他 Slot 的位置，显著提高了系统的熵和安全性。

## 2. 硬件辅助隔离 (Hardware-Assisted Isolation)

**概述**：
利用 CPU 提供的特殊指令集或模式来实现强隔离。代表性技术包括：
*   **Intel MPK (Memory Protection Keys)**：允许用户态程序在不切换页表的情况下快速更改内存页的权限（利用 PKRU 寄存器）。
*   **Intel SGX (Software Guard Extensions)**：提供 Enclave（飞地）机制，将敏感代码和数据加密隔离在受保护的内存区域中。
*   **ARM TrustZone**：将系统划分为 Secure World 和 Normal World 两个隔离环境。
*   **ARM PAN (Privileged Access Never)**：禁止内核态直接访问用户态数据。

**优点**：
*   **强安全性 (Strong Security)**：基于硬件强制实施，不仅防软件漏洞，还能防部分特权级攻击（如 SGX 防 OS 妥协）。
*   **低上下文切换开销 (Low Context Switch Overhead)**：MPK 等技术避免了昂贵的 TLB 刷新和页表切换。

**缺点**：
*   **资源受限 (Limited Resources)**：例如，Intel MPK 只有 16 个 Key，难以支持大量隔离域；SGX 的 EPC 内存大小有限。
*   **硬件依赖性 (Hardware Dependency)**：代码不通用，移植困难（x86 vs ARM）。
*   **性能开销 (Performance Overhead)**：虽然 MPK 快，但 SGX 的 Enclave 进出（ECALL/OCALL）开销巨大（数千 cycles），不适合高频交互的共享内存场景。
*   **复杂性 (Complexity)**：开发模型复杂，需要重构应用代码。

**本文的定位**：
本文方案是一种**软件定义的强隔离**，不依赖特定硬件（如 MPK/SGX），通用性强；同时通过**随机化**手段弥补了传统软件隔离（页表机制）在防御定向攻击上的不足，在性能（目标 < 300 cycles）和安全性之间取得了更好的平衡。

## 参考文献建议 (For Survey Section)

在撰写第二章时，可参考以下综述类文章（基于 Web 搜索结果整理，非特定下载论文）：

1.  **"A Survey on Address Space Layout Randomization"** (ACM CSUR 等类似期刊)：用于引用 ASLR 的演进和局限性。
2.  **"Hardware-Assisted Isolation Techniques: A Survey"**：用于引用 MPK, SGX 等技术的优缺点。
3.  **"Side-Channel Attacks on ASLR"**：引用说明 ASLR 面临的侧信道威胁，佐证本文“强隔离”的必要性。

