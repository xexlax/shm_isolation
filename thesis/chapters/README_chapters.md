# 论文章节说明（系统设计实现部分）

本目录包含基于当前系统设计实现撰写的论文章节，分为**第三章 系统设计**与**第四章 具体实现**两章，可与第二章「相关技术背景」衔接。

## 章节结构

| 章节 | 文件名 | 内容概要 |
|------|--------|----------|
| 第三章 | chapter3_design.md | **系统设计**：设计目标与问题分析、整体架构、核心概念（Slot/Subslot、SVMA、地址随机化、访问控制、RedZone 与缺页 Hook）、与现有机制对比、接口设计（IOCTL 与 mmap、核心数据结构、典型使用流程等） |
| 第四章 | chapter4_implementation.md | **具体实现**：实现架构与代码组织、内存池模块、地址映射模块、访问控制模块、Slot/Subslot API 与合法索引、缺页处理与 RedZone（shm_fault）、字符设备与 IOCTL、用户态接口与测试 |

## 与代码的对应关系

- **第三章 系统设计**：对应 `src/IMPLEMENTATION_STATUS.md`、`src/API_DOCUMENTATION.md`、`src/kernel/shm_core.h` 及整体架构与接口定义。
- **第四章 具体实现**：对应 `src/kernel/shm_pool.c`、`shm_mapping.c`、`shm_access_control.c`、`shm_api.c`、`shm_fault.c`、`shm_device.c` 及 `src/userspace/test_api.c`、`src/userspace/test_redzone_mmap.c`。

**待实现 / 可选实现**：第四章正文中已删除「当前待实现」类表述（如 Lazy 释放后异步回收、重随机化、页表映射的若干条件说明等），这些内容单独整理在 \`PENDING_IMPLEMENTATION.md\` 中，供开发与后续扩展参考。

后续可在此基础上增加第五章（实验与评估）、第六章（总结与展望），并与第二章参考文献统一编排。
