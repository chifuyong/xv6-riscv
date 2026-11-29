# 用 CLion 调试 xv6-riscv 完整教程

> 环境：Linux + CLion 2026.2 + QEMU 8.2.2 + gdb-multiarch 15.1
> 目标：在 CLion 里断点、单步、看寄存器、看页表、跟系统调用
> 核心结论：**QEMU 是“被调试的机器”，CLion 通过 GDB 远程协议连它，所以要用 CLion 的 `Remote Debug`，不是普通的 Run/Debug。**

---

## 0. 先理解原理（很重要）

```
┌──────────────┐    GDB remote 协议     ┌──────────────────┐
│    CLion     │  ←── TCP :26000 ───→  │  QEMU (gdbstub)  │
│  gdb-multiarch│                       │  模拟 RISC-V CPU │
└──────────────┘                        │  运行 kernel/kernel
                                        └──────────────────┘
```

- `kernel/kernel` 是一个 **裸机 ELF**，不是 Linux 可执行文件，**不能在宿主机上直接运行**。
- 真正“运行”它的是 QEMU；QEMU 自带 GDB stub，可以暂停 CPU、读写内存、读写寄存器。
- CLion 只负责当“遥控器”：加载 `kernel/kernel` 的符号，然后连到 QEMU 的 26000 端口。

所以调试流程永远是：

1. 编译出 `kernel/kernel`（带 `-ggdb` 调试信息）。
2. 用 QEMU 启动它，并加 `-S -gdb tcp::26000`（`-S` 表示启动就暂停，等调试器）。
3. CLion 的 `Remote Debug` 配置连上 26000。
4. 在 CLion 里打断点、F8 继续、F7 单步。

本仓库的 `make qemu-gdb` 已经帮你做了第 2 步。

---

## 1. 环境检查（30 秒）

在 CLion 底部打开 **Terminal**（`Alt+F12`），执行：

```bash
qemu-system-riscv64 --version     # 期望 8.2.2 或更高
gdb-multiarch --version           # 期望 GNU gdb 15.x
make -s print-gdbport             # 本机输出 26000
```

你机器上的实际情况（已确认）：

| 项 | 值 |
|---|---|
| QEMU | `/usr/bin/qemu-system-riscv64`，8.2.2 |
| GDB | `/usr/bin/gdb-multiarch`，15.1 |
| 调试端口 | `26000`（由 `uid % 5000 + 25000` 计算） |
| 内核符号 | `kernel/kernel`（Makefile 已带 `-ggdb -gdwarf-2`） |

> **关键坑**：CLion 自带的 GDB 不支持 riscv64。官方支持列表里没有 riscv。所以下面配置里必须手动选 `/usr/bin/gdb-multiarch`，否则会出现 “Architecture not recognized” 或断点全部失效。

---

## 2. 新建一个启动 QEMU 的脚本（已为你创建）

文件：`../scripts/run-qemu-gdb.sh`

```bash
#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

if [[ $# -ge 1 ]]; then
  GDB_PORT="$1"
else
  GDB_PORT="$(make -s print-gdbport)"
fi

echo "=================================================="
echo " xv6 GDB port : ${GDB_PORT}"
echo " QEMU is paused, waiting for CLion 'Remote Debug'."
echo " Quit QEMU    : Ctrl-A, then X"
echo "=================================================="

exec make CPUS="${CPUS:-1}" GDBPORT="${GDB_PORT}" qemu-gdb
```

用法（在 CLion Terminal 里）：

```bash
./scripts/run-qemu-gdb.sh          # 默认单核，端口自动算
./scripts/run-qemu-gdb.sh 26000    # 指定端口
CPUS=3 ./scripts/run-qemu-gdb.sh   # 三核
```

脚本会编译、启动 QEMU，并停在 `-S` 状态等 CLion 连接。看到 `*** Now run 'gdb' in another window.` 就说明 QEMU 已就绪。

> 为什么用单核 `CPUS=1`？调试内核时三核会让“为什么停在这个 CPU”变得复杂。先把逻辑调通，再用 `CPUS=3` 查并发问题。

---

## 3. 配置 CLion 的 Remote Debug（核心步骤）

### 3.1 打开配置窗口

`Run` → `Edit Configurations...` → 左上角 `+` → 选择 **Remote Debug**。

> CLion 2026.2 叫 **Remote Debug**；老版本可能叫 **GDB Remote Debug**，字段基本一样。
> **不要选** `Remote GDB Server`：那个是“通过 SSH 上传并启动 gdbserver”的，不适用于本机 QEMU。

### 3.2 按下面填写

| 字段 | 填什么 | 说明 |
|---|---|---|
| Name | `xv6-debug` | 随便起 |
| Client debugger / GDB | **Custom GDB binary**，路径 `/usr/bin/gdb-multiarch` | 绝不能用 bundled GDB |
| `target remote` args | `127.0.0.1:26000` | 如果失败改试 `tcp:127.0.0.1:26000` |
| Symbol file | `$PROJECT_DIR$/kernel/kernel`（绝对路径） | 必须指向编译出的 ELF |
| Sysroot | 留空 | 本机调试，不需要 |
| Path mappings | 留空 | 源码和符号在同一台机器 |
| Working directory | 项目根目录（如有该字段） | 保证相对路径能解析 |

`target remote` args 的另一种写法是 `localhost:26000`。本质就是生成一条：

```
target remote 127.0.0.1:26000
```

### 3.3 建议同时设置的全局 GDB 选项

在 **`~/.gdbinit`**（注意是家目录，不是项目目录）里加：

```gdb
set confirm off
set pagination off
set print pretty on
set disassemble-next-line on
```

不要在家目录写 `target remote`，否则每次启动 GDB 都会自动连端口，容易和 CLion 打架。

> 项目根目录的 `.gdbinit` 是 `make qemu-gdb` 自动生成的，里面有 `target remote`。
> CLion 出于安全考虑**默认不会自动加载项目里的 `.gdbinit`**，所以通常没影响。
> 如果你以前手动开启过 `set auto-load local-gdbinit on`，请把它关掉，或调试前 `rm -f .gdbinit`，否则会出现“连了两次/连错端口”。

### 3.4 保存

点 `Apply` → `OK`。现在你应该有两个东西：

- 一个终端里运行 QEMU 的脚本；
- 一个叫 `xv6-debug` 的 Remote Debug 配置。

---

## 4. 第一次调试：断在 main()

### 4.1 启动 QEMU

CLion 底部 **Terminal**：

```bash
./scripts/run-qemu-gdb.sh
```

看到：

```
*** Now run 'gdb' in another window.
```

保持这个终端不动。此时 QEMU 已暂停在复位入口。

### 4.2 打断点

在 `../kernel/main.c` 第 11 行 `main()` 左侧点红点；再在 `kernel/proc.c:425 scheduler()` 打一个。

### 4.3 启动调试

在右上角运行配置下拉框选 `xv6-debug`，点绿色虫子（`Shift+F9`）。

正常现象：

- Debug 工具窗的 Console 显示连接成功；
- 程序停在 `main`（或复位入口 `0x1000`，取决于断点生效时机）；
- `F8`（Resume）继续，命中断点会高亮当前行。

### 4.4 让系统真正跑起来

调试内核时，**QEMU 的“继续”由 CLion 控制**：

- 按 `F8` 继续，xv6 会启动到 `scheduler()`；
- 再 `F8`，`init`/`sh` 跑起来，终端里出现 `$`；
- 这时可以在 QEMU 所在终端里输入 `ls`、`echo hi`，同时在 CLion 里打断点观察内核。

### 4.5 结束

- 先在 CLion 停止调试会话（红色方块）；
- 再到 QEMU 终端按 `Ctrl-A` 然后 `X` 退出 QEMU；
- 下次重新运行脚本 + 重新点 Debug。

> CLion 的 “Restart” 对 QEMU 内核不适用：QEMU 进程退出后必须重新启动。把“启动 QEMU”和“连接调试”当成两步。

---

## 5. 调试操作手册（xv6 场景）

### 5.1 新手先打这几个断点

| 断点 | 位置 | 用途 |
|---|---|---|
| `main` | `kernel/main.c:11` | 看内核初始化顺序 |
| `kinit` | `kernel/kalloc.c:27` | 看物理页初始化 |
| `kvminit` | `kernel/vm.c:66` | 看内核页表建立 |
| `scheduler` | `kernel/proc.c:425` | 看进程如何被调度 |
| `usertrap` | `kernel/trap.c:38` | 看用户态陷入内核 |
| `syscall` | `kernel/syscall.c:132` | 看系统调用分发 |
| `sys_write` | `kernel/sysfile.c:83` | 看一次 write |
| `panic` | `kernel/printf.c:137` | 崩溃现场 |

### 5.2 看变量和结构体

在 Debug 工具窗的 **Variables** 里能直接展开；也可以在 **GDB** 标签页输入：

```gdb
p *p
p p->pid
p p->state
p *p->trapframe
p/x p->pagetable
p argv[0]
p *(struct proc*)0x...
```

CLion 的 Variables 视图对指针、结构体、数组支持很好；遇到类型歧义时用 GDB 的强制转换最稳。

### 5.3 看寄存器和汇编

- Debug 工具窗通常有 **Registers** 视图（没有就点工具窗右上角 `+` 或 `Layout` 里勾选）。
- GDB 控制台常用：

```gdb
info registers
p/x $pc
p/x $sp
p/x $satp
p/x $scause
p/x $sepc
x/10i $pc
disassemble
```

CLion 也有反汇编视图：在栈帧上右键，或使用 `Show Disassembly` 动作；找不到就直接用 GDB 的 `x/10i $pc`。

### 5.4 看内存 / 页表

```gdb
x/8gx 0x80000000          # 从内核基址看内存
x/16gx p->pagetable       # 一级页表
x/4i $pc
p/x *(pte_t*)p->pagetable
```

看 Sv39 页表时，按虚拟地址的 `9/9/9/12` 位手动取索引，逐级解引用。建议在 `kernel/vm.c:99 walk()` 下断点，然后：

```gdb
p/x va
p/x *pagetable
```

### 5.5 条件断点

右键断点 → `More` / `Condition`，例如：

```c
p->trapframe->a7 == 16
```

只在 `write` 系统调用时停下（`SYS_write` 在 `kernel/syscall.h:17` 是 16）。

### 5.6 观察点（Watchpoint）

在 Variables 里右键变量 → `Add Watchpoint`，或 GDB：

```gdb
watch p->state
```

注意：硬件观察点数量有限，内核里频繁写的变量会非常慢，建议只在精确定位时用。

### 5.7 求值表达式

`Alt+F8`（Evaluate Expression）可以直接输入：

```c
p->name
p->trapframe->a0
*(struct file*)p->ofile[0]
```

只读求值是安全的；**不要在内核调试时随意调用函数**（可能改状态、死锁）。

### 5.8 GDB 控制台在哪

Debug 工具窗 → **GDB** 标签页。所有 CLion 图形界面没覆盖的命令都在这里输入。`monitor` 命令会转发给 QEMU：

```gdb
monitor info registers
monitor info mem
```

---

## 6. 实战：跟一次 `write` 系统调用

1. 终端启动 `../scripts/run-qemu-gdb.sh`。
2. CLion 里在 `kernel/syscall.c:132 syscall()` 下断点，条件设为：

   ```c
   p->trapframe->a7 == 16
   ```

   （`16` 是 `SYS_write`。）

3. `Shift+F9` 连接；`F8` 让 xv6 跑到 shell。
4. 在 QEMU 终端输入 `echo hi`。
5. 断点命中后，在 GDB 里看：

   ```gdb
   p p->name
   p p->pid
   p p->trapframe->a7      # 系统调用号 16
   p p->trapframe->a0      # fd
   p p->trapframe->a1      # 用户缓冲区地址
   p p->trapframe->a2      # 长度
   ```

6. `F7`（Step Into）进入 `syscall()` 里的函数指针调用，跟到 `sys_write()` → `filewrite()`（`kernel/file.c:135`）→ 文件/管道/控制台。
7. 想回到用户态，清除断点后 `F8`；观察 `usertrapret` 相关逻辑可以在 `kernel/trap.c:100 prepare_return()` 下断点。

---

## 7. 常见问题排查

| 现象 | 原因 / 解决 |
|---|---|
| 连不上，`Connection refused` | QEMU 没启动、没加 `-S`、端口不对。`make -s print-gdbport` 确认；`ss -ltnp \| grep 26000` 看端口 |
| `Architecture not recognized` / 断点全灰 | 用了 CLion 自带 GDB。改成 `/usr/bin/gdb-multiarch` |
| 断点不命中、提示 pending | Symbol file 路径不对，必须指向 `kernel/kernel`；或源码路径映射不对 |
| 提示 `No symbol table loaded` | 没有先 `make`，或指到了旧文件。先 `make clean && make` |
| 连上就报 `Remote connection closed` | QEMU 已经退出/崩溃；看 QEMU 终端输出，重新启动 |
| CLion 里继续后终端没反应 | 正常：`-S` 时 CPU 是暂停的，必须按 `F8` 才跑 |
| 无法输入 xv6 shell | 不要把 QEMU 放在普通 Run 输出窗口；用 CLion Terminal（或 Shell Script 配置勾选 “Execute in terminal”） |
| `Cannot access memory` | 地址没映射，或还没开分页；先确认 `kvminithart()` 已执行 |
| 端口被占用 | 之前的 QEMU 没退：`pkill qemu-system-riscv64`，再重启 |
| `.gdbinit` 导致连了两次 / 端口错 | 项目根的 `.gdbinit` 是 make 生成的；`rm -f .gdbinit`，或关闭 `auto-load local-gdbinit` |
| 三核时断点乱跳 | 先用 `CPUS=1`；多核时用 `info threads` 看当前 hart，必要时条件断点 |
| 想看内核虚拟地址对应物理地址 | 在 GDB 里手工走页表，或用 QEMU `monitor info mem` / `monitor info registers` |

### 如果还是连不上，按这个顺序查

```bash
# 1. QEMU 是否在监听
ss -ltnp | grep 26000

# 2. 进程是否还在
pgrep -af qemu-system-riscv64

# 3. 直接用 gdb 验证（绕过 CLion）
gdb-multiarch
(gdb) set architecture riscv:rv64
(gdb) file kernel/kernel
(gdb) target remote 127.0.0.1:26000
(gdb) info registers pc
```

如果命令行 GDB 能连、CLion 不能，问题就在 CLion 配置（GDB 路径 / 端口 / symbol file）。

---

## 8. 每次调试的标准 SOP

- [ ] `make -j$(nproc)` 或让脚本自动编译
- [ ] `make -s print-gdbport` 确认端口
- [ ] Terminal 运行 `../scripts/run-qemu-gdb.sh`
- [ ] 等 `*** Now run 'gdb' in another window.`
- [ ] CLion 选 `xv6-debug`，`Shift+F9`
- [ ] 断点 → `F8` 继续 / `F7` 单步 / `F9` 运行到光标
- [ ] 看 Variables / Registers / GDB Console / 反汇编
- [ ] 结束：停止调试 → QEMU 终端 `Ctrl-A` `X` → 下次重来
- [ ] 并发问题先 `CPUS=1` 复现，再 `CPUS=3` 验证

---

## 9. 和 VS Code 配置的关系

仓库里 `../.vscode/launch.json` 已经有一份能用的配置（端口 26000、`gdb-multiarch`、`kernel/kernel`）。CLion 的配置本质完全一样：

| 概念 | VS Code | CLion |
|---|---|---|
| 调试器 | `miDebuggerPath` | Client debugger → Custom GDB |
| 连接地址 | `miDebuggerServerAddress` | `target remote` args |
| 符号 | `program` | Symbol file |
| 启动 QEMU | 手动 `make qemu-gdb` | Terminal 跑脚本 |

你现在用 CLion，就按第 3 节配一次，以后每次只做第 8 节的 SOP。

---

## 10. 建议的练习顺序

1. 断 `main`，用 `F7` 单步走完 `kinit → kvminit → kvminithart → procinit → ... → userinit`。
2. 断 `scheduler`，看 `p->name`、`p->state`、`swtch` 前后的 `sp/ra`。
3. 断 `syscall`，条件 `p->trapframe->a7 == SYS_write`，跟一次 `echo hi`。
4. 断 `usertrap`，在 shell 里故意触发一个 page fault（例如访问非法地址），看 `scause/sepc/stval`。
5. 断 `bget`/`bread`，在 shell 里 `cat README`，看 buffer cache 命中与磁盘读。
6. 断 `panic`，人为在代码里加一句 `panic("test")`，练习从崩溃现场反查。

把这 6 个练习做完，你就已经会用 CLion 调试 xv6 了。
