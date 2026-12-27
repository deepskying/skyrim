# 冰霜与瑟拉娜专属服装 1.0.0

在 MO2 中保留冒险工坊 2.17.0、冰霜、瑟拉娜与 Faster HDT-SMP，安装 build/CompanionHeirlooms-1.0.0-Workshop-2.17.1.zip，左侧排在三个原模组之后。右侧启用 BSHeirlooms.esp 和 SNHeirlooms.esp，分别排在 BingShuang.esp 和 SeranaNocturne.esp 之后。两个插件带 ESL 标记。合并包只覆盖工坊 DLL 和两种界面的入口及脚本样式，沿用原配置。单角色 ZIP 只有服装，需要另外更新工坊才能获得保护。

在铁匠锻炉制作主衣（皮革 3、皮革条 2）和对应配件（皮革 1、皮革条 2），通过随从换装功能装备。保留默认穿搭，不自动分发或切换。唯一表示工坊保护，可以重复制作。新套装借用原套装的鞋饰，保留蒙皮和物理绑定，修改漫反射贴图，未新增毛领、长靴或立体花饰。

| 插件 | 主衣与配件 | 局部编号 | 套装 |
|---|---|---|---|
| BSHeirlooms | 霜华圣歌、流霜袖 | 810、811 | 814 |
| BSHeirlooms | 凛冬行者、冬夜袖 | 820、821 | 824 |
| SNHeirlooms | 绯夜咏叹、蝶翼披肩 | 810、811 | 814 |
| SNHeirlooms | 荆棘女王、荆棘袖 | 820、821 | 824 |

工坊 2.17.1 识别 BSHeirloom、SNHeirloom 关键词以及冰霜原有 900–904 和瑟拉娜 820–825。正常磨损，归零卸下保留，强化失败降级，禁止工坊分解、交换和替换附魔。其他模组、控制台和商人交易不受此保护。

## 本地构建与验证

在仓库根目录使用 Python 3.12+、Pillow 和 NumPy，运行 python mods/heirlooms/build.py，可在命令末尾传入 MO2 的 mods 目录。仅供本地使用，依赖已安装原模组的私有模型和材质。使用启用 PyNifly 的 Blender 4.5 后台运行 preview.py，生成 build/front.png、build/back.png。预览省略人物、叠加闪光层及游戏内物理模拟。

先在 mods/workshop/native 构建 xmake build EquipmentWorkshop，在 mods/durability-manager/web 执行 npm run build 和 npm test。回到仓库根目录执行 python mods/workshop/packaging/package.py，再运行 python mods/heirlooms/package.py，后者检查套装、关键词、模型与贴图引用，逐字节比对除贴图路径外的原模型，验证合并压缩包。

实机验收使用测试存档，检查两人各自换装、跑动及读档，确认工坊显示金色专属标签。分别测试玩家和随从的损坏、修复、强化失败以及背包分解快捷键，并与普通装备对照。测试前保留安装前的存档。
