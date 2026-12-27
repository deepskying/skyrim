# 无形幻景树皮采集：Blubbo 兼容补丁 0.1.0

目标：本机 Skyrim SE 1.5.97。需要 `Blubbo_Trees_Variations_Nexus_noVanillaTrees.esp` 以及全部官方 DLC。

## 故障证据

2026-10-11 本机诊断日志：`IdleFurnitureExit` 正常收到，人物恢复到 `sit=0`；树木 `02004ABE` 未禁用、未阻止激活，但 `Activate()` 返回 false，任务仍在阶段 20，没有进入树皮入包和 GiveBark 回调。

插件检查发现 Blubbo 将任务树引用 `Dawnguard.esm:004ABE`、`Dawnguard.esm:004D3B` 的 NAME 从任务树改为 `Blubbo_Trees_Variations_Nexus_noVanillaTrees.esp:065DC7`。该美化树基对象没有 `PFIG` 采集物字段；原版任务树的采集物是 `Dawnguard.esm:01932B`（临时树皮，脚本调用原版 GiveBark）。缺失采集物与实际失败日志一致。

## 修复范围

创建一棵专供这两个任务引用使用的美化树副本，保留 Blubbo 的模型、树木参数和尺寸，补回原版采集物与采集声音。两个引用仅更换 NAME，其他字段（位置、旋转、缩放、标记等）保持 Blubbo 数据。普通景观树不增加采集物，不修改任务阶段或脚本。

ESP 带 ESL 标记，一个新 TREE、两个 REFR 覆盖。沿用来源插件的 WRLD/CELL 子组路径和主文件顺序，不复制世界/单元记录来覆盖其他环境模组。本补丁是本机已诊断版本的兼容补丁，构建器会拒绝与当前记录结构不同的源插件。

## 安装及验证

1. 退出游戏，在 MO2 安装并启用本模组。
2. 右侧勾选 `CanticleBarkBlubboPatch.esp`，放在 Blubbo 和其他修改这两棵树的插件之后。
3. 保持树皮诊断版 0.1.1 启用，读取采集前阶段 20 的存档，采集后等待约 15 秒。
4. 预期树木 Activate 返回 true、出现 BARK_CONTAINER / GIVE_BARK 日志，任务到阶段 30。仍须游戏实测；离线结构校验不代替引擎加载和采集验证。

若其他模组在运行时交换基对象，或存档已保存了额外的树木状态，仍可能需要进一步处理。先使用测试前存档验证。本补丁不重置对象，也不修改存档文件。

构建：`python mods/canticle-bark-compatibility/source/build.py`。输出在 `build/release`、`packaging`。已有景观插件和游戏主文件均只读。
