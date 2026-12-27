# 无形幻景树皮采集恢复补丁 0.2.0

目标：本机 Skyrim SE 1.5.97，Dawnguard，无形幻景 DLC1VQ06 阶段 20。0.1.1 新增 PapyrusUtil 独立文件日志，需要本机已安装的 PapyrusUtil 3.9；不依赖 Papyrus 日志开关。运行时另加载本补丁的 `CanticleBarkLog.pex`。

这是待游戏实测的恢复版。提前注册 `IdleFurnitureExit`，检查注册结果，跟踪家具激活、退出事件、树木采集、临时树皮入包及原版 `GiveBark()` 调用。不直接添加树皮或调用 SetStage，不调整人物控制或动作图。

0.2.0 的追加证据是原生日志对任务树报告 `no native object bound to the script object`。因此树木调用返回 false 不能仅解释为缺失采集物；0.1.0 的美化基对象兼容补丁不足以恢复存档中的原生引用绑定。0.2.0 在原始采集返回 false 且随后仍处于阶段 20 时，检查持刀全局、barkGiven=0 和真实树皮别名非空，然后调用原版 GiveBark。该函数负责给真实树皮、清理临时树皮并更新任务。恢复不会发生在未收到退出事件、其他任务阶段或树皮已经给过的情况下。已保存的失效树木引用本身不会因此被修复。

使用 Bethesda 原有脚本名和属性，无新增 ESP。仅覆盖 `DLC1VQ06AncestorTreeActivator.pex`、`DLC1VQ06BarkScript.pex`。正常采集仍走原版流程；收到退出事件且阶段到达 30 后才禁用采集触发器。10 秒未收到退出事件时只报告并清理本补丁监听；此时允许再次尝试，不执行自动采集。检测时间使用游戏实际运行时间，菜单/控制台暂停时不会正常计时。

## 测试

1. 完全退出游戏，从 MO2 安装 `packaging/CanticleBarkDiagnostic-0.2.0.zip`，勾选并放在其他脚本修复之后；脚本恢复本身不需要右侧插件勾选。已有版本时可备份后覆盖原有模组目录。树木美化兼容 ESP 可以继续保留。
2. 0.1.1 的主要日志直接写入游戏根目录 `SkyrimSE/CanticleBarkDiagnostic.log`。如需引擎脚本错误，再额外打开当前档案及插件 INI 的 Papyrus 日志设置；不是独立日志的前提。独立写入失败会出现通知，并将该条记录输出到游戏控制台。
3. 从 SKSE 启动，读取采集前的阶段 20 存档，点击一棵树。先不要打开控制台，等待约 15 秒并观察诊断通知，再查看任务是否推进。
4. 优先读取游戏根目录 `CanticleBarkDiagnostic.log`，每条记录包含版本、时间和事件。本文件追加写入，重启不清空。如引擎日志可用，再读取 `Documents/My Games/Skyrim Special Edition/Logs/Script/User/CanticleBarkDiagnostic.0.log` 和 `Logs/Script/Papyrus.0.log`；用户日志在重载时可能轮换。

通知含义：`harvest complete` 为成功；`no exit event` 为未收到退出事件；`exit OK, no quest progress` 为收到事件但后续采集未推进；`event registration failed` 为注册失败。

日志按 `REGISTER -> FURNITURE_ACTIVATE -> EXIT_EVENT -> TREE_ACTIVATE -> BARK_CONTAINER -> GIVE_BARK_BEFORE/AFTER -> VERIFY` 定位断点。恢复路径另有 `RECOVERY_GIVE_BARK begin/end`，成功应显示 stage=30、barkGiven=1。Papyrus 是异步执行，部分日志行可能交错。树木 `Activate()` 返回 true 只表示激活请求成功，不能单独证明获得了树皮。`COMPAT_PLUGIN` 直接查询当前游戏内兼容插件的新增树基对象，避免将存档中的旧插件映射列表误当作当前加载列表。

使用独立测试存档。退出游戏后可禁用本补丁并读取测试前存档，恢复原流程；不要把诊断过程中写入的新状态当作已验证的正式修复。编译和打包验证不能证明游戏内根因，须靠本次日志判断。

## 构建

`python mods/canticle-bark-diagnostic/source/build.py`

使用本机 Creation Kit PapyrusCompiler 及游戏源码依赖。输出位于模块 `build/release` 和 `packaging`，不会修改游戏、MO2 配置或存档。
