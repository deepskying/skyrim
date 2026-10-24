# 幽影箭 · 幽焰尖刺 0.11.0

按 `art/concepts/2026-10-24-shadow-ghostflame/shadow-ghostflame-v1.png` 的已确认方向重新制作，替换 0.10.0 的夜翼刃。名称仍为幽影箭，模型路径仍为 `dark.nif`、`dark_flight.nif`。不改动 ESP、法术分类、伤害与存档身份。

## 造型与材质

主体为细长主尖，两侧长短错落的幽焰向外隆起再回卷，根部增加一片短焰。所有焰体沿三维曲线扫掠有厚度的截面，真实闭合，有可从侧面观察的体积。尾部三片 S 形火舌向箭扣方向渐细扭转，箭扣前留出空间；深靛细杆上有一道实体螺旋光脉。

保留蓝紫色实体自发光，独立连续明暗渐变贴图与共享法线提供平滑层次，细窄实体亮脊强化光泽，不依赖透明折射、体积烟雾或概念图投影。效果图中的细碎绘画纹理与反光并未逐像素复制。游戏辉光仍取决于实际渲染环境。

箭头最大半径 2.496，尾部最大半径 2.685，主杆半径 .40；主尖实体端面 Y=.07，箭扣末端 Y=57.94。沿用原版挂点、碰撞及背部五箭排列。装备模型无粒子，飞行保持蓝紫短寿命光点。实体单箭 13,836 个三角形，箭组复制与其他箭矢使用相同结构。

## 重建与检查

使用仓库 Blender 随附 Python 依次运行：

1. `source/shadow_ghostflame.py`，准备独立的 `ghostflame011/facets.dds`。
2. `source/build_models.py --shadow-ghostflame`，生成幽影箭三个 NIF。
3. `source/verify_release.py --models-only --shadow-ghostflame`，校验闭合、绕序、真实厚度、尺寸、材质、粒子与挂点。
4. `source/stage_nature_shadow.py --shadow-ghostflame`，发布三个幽影箭文件与独立贴图，并核对其他数据文件哈希不变。
5. `source/verify_release.py`，校验完整插件及 36 个 NIF。
6. Blender 后台运行 `source/render_geometric_selected.py -- --shadow-ghostflame`，渲染实际 NIF 的发光造型、90 度侧视、白模和可编辑场景。
7. 构建装备工坊原生插件并运行工坊打包脚本，生成 `EquipmentWorkshop-2.5.6.zip`。

常规完整模型构建入口已同步指向幽焰尖刺版，显式 `--nature-shadow-redesign` 仍可复现历史夜翼版。毒棘箭源与二进制资源保持原状。

## 安装

`source/install_nature_shadow.py --shadow-ghostflame --check` 只核对安装来源；关闭游戏后，去掉 `--check` 执行有备份的定向更新。仅覆盖幽影箭资源、独立贴图、工坊版本 DLL 与 MO2 版本元数据，其他文件、配置、插件顺序和 ESP 保持不变。安装记录写入 `build/ghostflame-installation.json`，其中包含备份目录及更新后的哈希。

离线检查不能代替游戏验收，仍需检查第一人称拉弓、背部箭组、飞行、命中及 ENB/Community Shaders 下的亮度。
