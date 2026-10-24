# 毒棘箭 A 与幽影箭 B — 资源版 0.10.0

选图来自 `art/concepts/2026-10-24-poison-shadow`，最终选择为毒棘箭 A「棘蕊」与幽影箭 B「夜翼」。箭头、杆、尾均为实体网格，自发光面保留可见分面明暗，插画中的细密表面纹理不以图片投影替代几何。

毒棘箭采用中央毒刺、三片有厚度的弯曲花瓣、花萼短棘、两圈细藤与两片小叶，尾部三片叶形翼。颜色为蓝绿、深青与薄荷亮边。幽影箭采用一体式不对称翼刃、两处深凹口与立体中脊，杆部两条光棱，尾部三片折角翼。颜色为深靛与蓝紫亮边，没有悬浮碎片。

尺寸沿用已校准箭矢：箭头最大半径 2.496，尾翼 2.685，主杆半径 0.40，实体箭尖 Y=.07，箭扣末端 Y=57.94。细藤与小叶是附着装饰，略超出主杆表面。装备及背部六套网格无粒子；飞行包含两个有限容量、短寿命发射器，每个每秒 8 个光点，命中使用一次性短促光点。

基础 AMMO 与 PROJ 的四条 FULL 名称记录改为毒棘箭和幽影箭。补丁逐条核对 587 条记录，除四条名称外其他子记录保持一致。FormID、EditorID、文件路径、法术分类、伤害及保存身份不变。运行时 `OutputName` 使用新家族名，旧箭读档恢复绑定后随之更新。没有改写法术家族判定；若某个第三方法术仍归入错误家族，应另核对其抗性、关键字与评分。

## 构建

使用 `reference/bow-tools/blender-4.5.13-windows-x64/4.5/python/bin/python.exe` 依次运行：

1. `source/nature_shadow_redesign.py`：准备独立分面贴图。
2. `source/build_models.py --nature-shadow-redesign`：构建六个装备、飞行、命中 NIF。
3. `source/verify_release.py --models-only --nature-shadow-redesign`：原生重读、图引用、闭合边、绕序、尺寸、材质与粒子颜色/速率验证。
4. `source/patch_arrow_names.py`：只更新四条 FULL，并验证记录身份及其他数据。
5. `source/stage_nature_shadow.py`：发布六个模型与一个独立贴图，共享贴图先核对一致，其他数据文件以哈希保护。
6. `source/verify_release.py`：校验完整 ESP 与全部 36 个 NIF。
7. Blender 后台运行 `source/render_geometric_selected.py -- --nature-shadow-redesign`：导出实际 NIF 发光预览、90 度侧视、白模及可编辑场景。
8. 构建 `mods/workshop/native` 的 `EquipmentWorkshop`，构建工坊前端，运行 `mods/workshop/packaging/package.py`，生成 `EquipmentWorkshop-2.5.5.zip`。

`redesign_geometry`、`energy_geometry` 与常规模型构建入口均已指向新版两款模型，后续完整重建会沿用新设计。旧版独立外观包的显式参数仍可用于历史复现。验证时修正了固定元素适配头文件生成器与现行 familyIndex 结构的偏差，现有原生头文件保持不变。

## 验收边界

预览由实际 NIF 几何、UV、贴图和材质颜色渲染，不能代替游戏引擎中的效果验收。仍需检查第一人称拉弓、背部箭组、飞行命中、ENB/Community Shaders 下的亮度，以及旧存档中的名称恢复。

游戏运行时不覆盖安装文件；关闭游戏后可用 MO2 安装新版工坊压缩包，或执行 `source/install_nature_shadow.py` 安装有备份的定向更新。加 `--check` 可在不写入安装目录的情况下核对来源与文件。该脚本保护配置、加载顺序及其他资源，并验证实际覆盖来源。
