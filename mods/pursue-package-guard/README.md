# Pursue Package Guard 0.1.0

针对 Skyrim SE 1.5.97 的实验性 SKSE 插件。2026-12-19 阿尔沃和 12-26 格罗斯塔两次崩溃都在 Pursue 的第 2 号输入（从 0 开始）解析期间发生，返回地址为 0x41B1DE。此时 R8 为零，SkyrimSE.exe+0x3FA70E 的间接调用尝试读取地址 8。日志不能确定哪个模组导致输入异常。

## 安装和验证

用 MO2 从压缩包安装并勾选 PursuePackageGuard。保留原存档副本，重启游戏，在「文档」下 My Games/Skyrim Special Edition/SKSE/PursuePackageGuard.log 中确认出现 installed。若出现 Unexpected instructions 或 Unsupported runtime，插件没有打补丁。

保持其他模组不变，读取事发前存档，重复心木木材厂附近的原有操作。检查 NPC 后续移动、追赶与对话。出现 Null package dispatch skipped 表示实际拦截，记录前 16 次和之后每逢 2 的幂次的累计次数。已核对的调用点会尝试记录 actorRefID，其他调用点标记 unknown。若计数持续增长或 NPC 卡住，请保留日志，退出并取消勾选插件后用原档对照。没有拦截记录的成功运行不能证明修复有效。

## 范围

启动时校验 0x3FA6F9 起的 49 字节，仅在内存中替换 0x3FA709 的 5 字节 LEA。R8 非零时重放 LEA 并继续原调用。R8 为零时保留 0x3FA6A2 已清空的输出，返回零并走 0x3FA721 的原生退出路径。此保护对该共享函数的所有调用者生效，可能导致异常 AI 输入被跳过。它不修复数据来源，不处理非空悬空指针或非空表中的无效函数地址。插件不写存档。

## 构建

在 native 目录依次运行 xmake f -y -m release、xmake build -y PursuePackageGuard、xmake build -y PackageGuardTests 和 xmake run PackageGuardTests。测试在模拟栈帧上直接执行生成的 x64 代码及原函数尾部。运行 packaging/package.ps1 打包。离线测试不覆盖游戏内 AI 行为。
