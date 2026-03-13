# LaTeX 版第 2--4 章说明

本目录包含论文**第二章 相关技术背景**、**第三章 系统设计**、**第四章 具体实现**的 LaTeX 版本，与 `../chapters/` 下同名 Markdown 内容对应，可直接纳入学位论文主文档。

## 文件列表

| 文件 | 对应章节 |
|------|----------|
| `chapter2_background.tex` | 第二章 相关技术背景 |
| `chapter3_design.tex` | 第三章 系统设计 |
| `chapter4_implementation.tex` | 第四章 具体实现 |
| `main_chapters.tex` | 可选：仅含 2--4 章的最小主文档示例 |

## 使用方式

### 方式一：纳入已有论文主文档

在主文档（如 `thesis.tex` 或 `main.tex`）中，在合适位置使用：

```latex
\include{latex/chapter2_background}
\include{latex/chapter3_design}
\include{latex/chapter4_implementation}
```

或使用 `\input{...}`（不另起页）。主文档需支持 `\chapter`（即使用 `report`、`book` 或 `ctexrep`/`ctexbook` 等文档类）。

### 方式二：单独编译 2--4 章

```bash
cd thesis/latex
xelatex main_chapters.tex
# 若有参考文献
bibtex main_chapters
xelatex main_chapters.tex
xelatex main_chapters.tex
```

## 依赖宏包与文档类

- **中文**：`ctex` 或 `xeCJK`（推荐使用 `ctex` 文档类，如 `ctexrep`）。
- **表格**：`booktabs`（\toprule、\midrule、\bottomrule）。
- **代码**：`listings`（第三章中的 C 代码块）。
- **长标识符断行**：`seqsplit`（见下）。
- **参考文献**：`biblatex` 或 `bibliography`，需自建 `.bib` 并在正文中使用相同 citation key。

各章 `.tex` 中仅使用标准命令与上述宏包，不依赖特定模板；若学校提供模板，将本目录下三个 chapter 文件复制到模板对应目录并修改路径即可。若将 chapter 文件从**其他主文档** \include/\input 进来，需在该主文档导言区加入：`\usepackage{seqsplit}` 与 `\newcommand{\longcode}[1]{\texttt{\seqsplit{#1}}}`（或通过公共 style 文件引入），否则会报未定义命令。

### 长变量名不断行溢出

含下划线的长变量名（如 \texttt{SHM\_DEFAULT\_SUBSLOT\_SIZE}、\texttt{shm\_map\_physical\_to\_virtual\_at}）在窄栏或小页宽下容易超出边界。处理方式：

1. **正文中的长代码**：用 `\longcode{SHM\_DEFAULT\_SUBSLOT\_SIZE}` 代替 `\texttt{SHM\_DEFAULT\_SUBSLOT\_SIZE}`，可在合适位置断行。
2. **加粗的长名称**（如条目标题）：用 `\textbf{\seqsplit{SHM\_DEFAULT\_SUBSLOT\_SIZE}}`，使名称可断行。
3. **代码块（listings）**：`main_chapters.tex` 中已设置 `breaklines=true`、`breakatwhitespace=false` 与 `literate={\_}{\_\allowbreak}{1}`，长行会在下划线后断行。若自建主文档，请同样配置 \lstset。

## 参考文献占位（第二章）

第二章中使用了以下 \cite 占位，需在 `.bib` 中定义对应 key（或改为贵校模板要求的引用方式）：

- `ref:ipc-survey`：IPC 综述（如 IEEE Access 等）
- `ref:zerocopy-survey`：零拷贝/共享内存综述（如 ACM CSUR）
- `ref:dpdk-survey`：DPDK 相关（如 IEEE COMST）
- `ref:linux-kernel`：Linux 内核相关（如 Robert Love）
- `ref:cortenmm`：CortenMM (SOSP 2025)
- `ref:ffmalloc`：FFmalloc (USENIX Security 2020)
- `ref:mesh`：Mesh (PLDI 2019)
- `ref:panic`：PANIC (CCS 2023)

可与 `../references_draft.md` 中的条目对应后写入 `.bib`。

## 代码列表（第三章）

第三章包含一段 C 结构体代码（\texttt{struct shm\_slot\_info}），使用 \texttt{listings} 的 \texttt{lstlisting} 环境。若下划线显示异常，可在导言区为 listings 增加：

```latex
\lstset{literate={_}{\_}{1}}
```

或使用 \texttt{escapeinside} 等方式处理下划线。
