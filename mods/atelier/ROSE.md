# 荆棘女王 · 绯棘礼裙 0.1.0

独立试穿包 AtelierRose.esp 带 ESL 标记，依赖 Skyrim.esm 和 Dawnguard.esm。无需启用 Atelier.esp。没有随从记录、默认穿搭覆盖或自动发放脚本。用 Mod Explorer 选择 AtelierRose.esp 取出物品 AtelierRoseQueen（本地编号 0x800），也可以在锻造炉用一张皮革制作。

仅支持女性人形，固定版型，占用 32 号槽，头、手和鞋另配。长裙和垂袖随角色骨骼运动，不含 SMP 和 BodySlide。建议在单独存档测试转身、奔跑、下蹲、坐姿和手腕衔接。物品带 AtelierHeirloom 关键词，旧冒险工坊 2.17.0 不提供对应的耐久归零保护。试装后可退回原存档并停用本包。

## 本地重建

在仓库根目录依次运行以下命令。Python 需要 NumPy 和 Pillow，Blender 4.5 需要启用 PyNifly 28。模型脚本从本机 MO2 的 SeranaNocturne 下读取 qt378.nif 的骨骼变换，服装几何与织物贴图均由脚本生成。预览按导出的 NIF 读取几何和颜色贴图，灯光与材质使用 Blender 设置。

```powershell
python -X utf8 mods/atelier/rose_textiles.py
$blender = 'reference/bow-tools/blender-4.5.13-windows-x64/blender.exe'
& $blender -b --python-exit-code 1 -P mods/atelier/rose_mesh.py
python -X utf8 mods/atelier/rose_pack.py
& $blender -b --python-exit-code 1 -P mods/atelier/rose_preview.py
```

输出在 mods/atelier/build 下，包括 Rose 目录、AtelierRose-0.1.0.zip 和 ThornQueen.png。重建不会自动覆盖 MO2 的安装目录。
