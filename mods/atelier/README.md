# 绮装阁 Atelier 1.0.0

本地服装改制项目，供本机 Skyrim SE 1.5.97 使用。仅提交构建源码。模型、贴图、物理和滑块来自本机已安装的素材包，未核实再分发许可，请勿公开分发生成的资源包。

## MO2 安装

1. 安装 build/Atelier-1.0.0.zip，启用 Atelier.esp。它带 ESL 标记，只引用 Skyrim.esm 和 Dawnguard.esm。使用女性 CBBE/3BA 身形、对应骨骼、RaceMenu 高跟偏移和 Faster HDT-SMP。没有男性模型。无需安装两位随从、旧服装包或原素材 ESP。
2. 使用冒险工坊 2.17.0 或 2.17.1 时，另装 build/Atelier-Workshop-2.17.2.zip，左侧优先级高于现有工坊与旧专属服装补丁。该包更新 DLL 和两种界面的入口与脚本样式，沿用原工坊配置。新版工坊若已支持 AtelierHeirloom，无需降级。旧版工坊无法保护新衣服。
3. 可选安装 build/Atelier-BodySlide-1.0.0.zip。需要 CBBE 的手脚基础滑块。搜索 Atelier，按自己的身形重建，输出优先级高于主包。15 个项目包括三双 Lux 鞋，立领为固定模型。主包已有预构建网格。
4. 铁匠锻炉制作，主衣消耗皮革 3、皮革条 2，其他部件消耗皮革 1、皮革条 2。通过随从换装功能搭配，保留原有默认服装。可重复锻造。未加入自动分发或自动换装。

| 名称 | 局部编号（十六进制） | 依次对应 |
|---|---|---|
| 霜翼战姬 | 810–813 | 银翼胸甲、过膝战靴、霜纹护手、霜翼披风 |
| 极光之梦 | 820–822 | 星海长裙、月光鞋、流光袖 |
| 暗鸦夜巡 | 830–832 | 夜巡猎装、暗影靴、夜鸦护手 |
| 永夜王权 | 840–842 | 王庭礼裙、蕾丝立领、蚀日披风 |
| 绮装阁 | 853、85A、85D | 03 珊瑚镂空踝靴、10 雪绒系带靴、13 暗纹露趾长靴 |

16 件装备共用 AtelierHeirloom 关键词。工坊 2.17.2 正常计算磨损，归零卸下保留，强化失败降级，禁止工坊回收、交换和替换附魔。只约束工坊，不能防止其他脚本移除物品。

## 本地构建

素材来自 BDOR Pack、Cosplay Pack Gala、QueenYharnamDress 和 Luxury Collection for CBBE。保留原始服装剪裁、蒙皮和物理配置，调整配色、图案、披风形状与装备槽位。三双 Lux 使用原始漫反射贴图与高跟偏移。预览采用基础材质，略去身体及部分重叠高光层，未模拟游戏物理。

使用仓库的 PyNifly、Blender 4.5 和 Python 3.14，安装 NumPy、Pillow、lz4。先在 mods/workshop/native 运行 xmake build EquipmentWorkshop，在 mods/durability-manager/web 运行 npm run build 和 npm test。回仓库根目录运行 python mods/atelier/atelier.py，生成并验证主包和可选包。使用 Blender 后台运行 preview.py 生成正背面预览，运行 lux_preview.py 查看原鞋型，增加参数 -- --selected 查看入选鞋型。

验收时用测试存档检查第三人称和第一人称、手腕脚踝接缝、跑动坐姿、长裙与披风碰撞、高跟离地、角色换装、读档及耐久归零后的修复。当前未经过游戏实测，混穿可能穿模，尤其是长靴搭配贴身长裤和披风搭配蓬裙。
