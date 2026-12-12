# 冰霜 BingShuang 1.2.2

1.2.2 迁入 `mods/bing-shuang`，支持离线构建。打包后的私有路径统一使用 BingShuang，原始资源名只用于读取输入文件。插件名、局部 FormID 和外观保持不变。

1.2.1 移除嘴角下方的小痣，在妆容图右侧外眼角下方加入一枚冰蓝六角雪花。仅更新面部妆容贴图。若要恢复 1.2.0 的妆容，可从 MO2 下的 `BingShuang-1.2.0-before-snowflake` 还原游戏目录中的 `00000805.dds` 和项目中的 `appearance/tint.dds`。

1.2.0 调整日常外观。独立虹膜和妆容贴图位于 `appearance/iris.dds` 与 `appearance/tint.dds`。构建器同步更新 Angelw、头模的发色参数、眉色、NPC 肤色和专属发色记录。面部几何、默认套装与法术保持原样。兼容补丁沿用 1.1.0。

外观回退时关闭游戏与 MO2，从 MO2 下的 `BingShuang-1.1.0-before-appearance-20261212/mods/随从模组-冰霜-BingShuang` 覆盖回同名模组目录。源码备份位于同级备份根目录的 `project` 中。无需还原整套配置。

冰霜会在裂谷城「蜂与钩」出现。独立本体 `BingShuang.esp` 带 ESL 标记，主文件为 Skyrim.esm、Dawnguard.esm 和 Dragonborn.esm。启用 Faster HDT-SMP 以支持 Angelw 和弥光袍的物理效果。假发属于默认服装，可被换装系统替换。原有头发留作摘下假发后的发型。

1.1.0 将独立插件从 `Sooyeon.esp` 改为 `BingShuang.esp`，更新 EditorID 及 FaceGen 路径，保留局部编号。原合集中的角色仍叫「修颜」。游戏将改名的插件视为新文件，旧存档不会自动转移随从状态。请勿同时加载新旧版本。

## 与原合集共存

当前 MO2 配置按以下顺序加载。

1. `PostHalloween_Followers.esp`
2. `BingShuang.esp`
3. `BingShuang - PostHalloween.esp`

第三项是可选兼容补丁。它将原合集的放置引用 0x898 设为初始禁用，沿用合集的蜂与钩 CELL 数据。独立版也沿用这一 CELL 数据，请让现有的后置室内补丁保持原排序。若移除原合集，请同步停用第三项。已招募原修颜的旧存档不会自动把任务、物品和随从状态迁移过来，优先在新档测试。

安装时已从本机 `-follower_DISTR.ini` 移除针对旧角色 `0Sooyeon` 的七条物品分发。备份位于 MO2 下的 `Sooyeon-backup-1.0.0`。回退时停用本体与兼容补丁，按需从备份恢复旧规则。不要用整份旧配置覆盖后续新增的模组。

## 剧情开发

下表均为 **BingShuang.esp 内的局部 FormID**。使用插件名和局部 ID 定位，运行时加载位置可能随配置变化。原合集有相同数字的记录。

| 用途 | EditorID | 局部 FormID |
| --- | --- | --- |
| NPC 基础记录 | BingShuang | 0x805 |
| 蜂与钩的持久引用 | BingShuangRef | 0x898 |
| 专属种族 | BingShuangCustomRace | 0x871 |
| 默认套装 | BingShuangDefaultOutfit | 0x86D |

剧情任务可将指定引用别名指向 `BingShuangRef`，复用场景中现有的角色。保持以上编号和插件名稳定。默认装备依次为弥光袍、手套、迷狂白色高跟鞋、光环 3b、Angelw，对应 0x900 至 0x904。新记录从 0x930 起规划。当前版本未添加任务和新对白。

## 开发文件

- `data/follower.json` 管理版本、姓名、肤色和发色。每次发布更新这里的版本号。
- `source/build.py` 生成本体与可选兼容补丁，校验记录、装备槽位及资源引用。
- `appearance/` 保存虹膜和妆容 DDS。更换贴图时保留 UV 布局与格式。
- `assets/inputs.json` 记录 86 个输入文件的 SHA-256。原始插件、模型、物理配置和贴图保存在本地 `assets/inputs.zip`。Git 不包含此压缩包和 `build/` 下的产物。迁移电脑时需单独复制并备份该压缩包。公开分发前请核实第三方资源授权。

## 离线构建与校验

使用 Windows、Python 3.12 或更高版本和标准库，从仓库根目录运行。已保存资源包时无需安装游戏或 MO2。

```powershell
python mods/bing-shuang/source/build.py
python mods/bing-shuang/packaging/test_update.py
```

输出为 `build/BingShuang-<版本>.zip` 和 `build/PostHalloween-Bridge-<版本>.zip`。测试会在临时目录中模拟原资源布局、安装和回退，不读取实际 MO2。

若缺少输入包，可在原始随从合集、千图、Luxury Collection、Witchy Accessory Pack Extravaganza 和 YunDao 均可用时重新采集。脚本读取 MO2 的 `-clean-` 配置和松散文件。哈希不一致时停止，保留原有清单及归档。

```powershell
$mo = 'C:\Users\linos\Desktop\games\+skyrim\MO2'
python mods/bing-shuang/source/capture.py $mo
```

## 更新现有安装

关闭 MO2 和游戏。更新工具查找现有的「随从模组-冰霜-BingShuang」目录。如果「----兼容-冰霜-PostHalloween」目录也存在，工具会一起更新。它保留配置档案和加载顺序。首次安装通过 MO2 加载压缩包。

```powershell
$mo = 'C:\Users\linos\Desktop\games\+skyrim\MO2'
python mods/bing-shuang/packaging/deploy.py $mo
python mods/bing-shuang/source/build.py --verify "$mo\mods\随从模组-冰霜-BingShuang" --bridge "$mo\mods\----兼容-冰霜-PostHalloween"
```

没有兼容补丁时省略 `--bridge` 和对应路径。更新成功后，旧目录保存在 MO2 下的 `BingShuang-backups/<备份编号>`。回退会保留被替换的版本。

```powershell
python mods/bing-shuang/packaging/deploy.py $mo --restore "备份编号"
```

将占位符替换为更新时输出的编号。进游戏后检查蜂与钩是否只有一位冰霜，确认招募、读档、头发物理和雪花妆容。
