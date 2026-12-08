# FPGA HDL Static Analyzer

面向 FPGA RTL 工程的工业级静态编码规范与设计风险分析工具，支持 **Verilog / SystemVerilog** 与 **VHDL**，核心检查依据为：

- **GJB 10157-2021**：《军用可编程逻辑器件软件 Verilog 语言编程安全子集》（完整覆盖全部 110 条规则：68 条强制准则 `R-X-X` + 42 条建议准则 `A-X-X`，含第 11 章异步逻辑与跨时钟域 CDC 检查）
- **GJB 9765-2020**：《军用可编程逻辑器件软件编程语言安全子集—VHDL 语言篇》（完整覆盖 110 条规则：41 条强制准则 + 69 条建议准则，含跨时钟域同步、状态机安全综合属性与并发锁存器检查）

## 核心特性

- **双标准完整规则库（220 条）**：覆盖基本书写版面、声明命名、层次化结构、时钟与复位、触发器/锁存器/三态缓冲器、位宽与运算符、赋值与分支循环语句、状态机结构与编码、异步逻辑/CDC 与综合属性。
- **细化 RTL IR 与数据流引擎**：内置递归下降常量求值（`parameter`/`localparam`/`generic`/`$clog2`/`**`）、参数化位宽推导、组合逻辑可达图、跨时钟域（CDC/RDC）与两级同步器链路分析、多进程 FSM 转移图与汉明距离检查。
- **高性能多线程分析**：$O(N)$ 线性预索引 + 哈希化时序合并 + 多线程并行文件解析与规则调度，百文件级工程亚秒级完成并保证输出 100% 确定性。
- **多形态报告与桌面工作台**：提供纯 C++20 命令行工具 `fpga_analyzer_cli` 与基于 Qt 6 的中文桌面端 `FPGA HDL Static Analyzer.app`，支持 JSON、HTML（含交互筛选）、SARIF、Text、CSV 及带源码快照的 Word（`.docx`）报告导出。

## 快速构建与验证（macOS arm64）

```sh
# 1. 一键编译、执行全部 CTest 回归并生成签名后的 macOS 发布包与 ZIP
MAC_BUILD_JOBS=8 ./scripts/build_macos.sh

# 2. 单独运行命令行分析
./build/macos-arm64-release/fpga_analyzer_cli --version
./build/macos-arm64-release/fpga_analyzer_cli --list-standards
./build/macos-arm64-release/fpga_analyzer_cli --standard gjb10157 --format json --fail-on none ./rtl
./build/macos-arm64-release/fpga_analyzer_cli --standard gjb9765 --format html --output report.html ./rtl
```

## 目录结构

- `src/core/`、`src/parser/`、`src/analysis/`、`src/database/`、`src/project/`、`src/report/`：纯 C++20 核心分析库 `fpga_core`（不依赖 Qt）
- `src/cli/`：命令行入口 `fpga_analyzer_cli`
- `src/gui/`：Qt 6 桌面应用 `fpga_analyzer`
- `tests/`：单元、集成、精度与 GUI 冒烟回归测试集
- `docs/`：架构、配置、规则矩阵与发布说明文档
- `scripts/`：macOS/Windows 构建打包与完整性校验脚本
- `THIRD_PARTY_NOTICES.md`：开源第三方组件（Qt 6、Yosys 预处理器）许可声明
