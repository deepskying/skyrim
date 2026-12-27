# 草地材质修复 1.0.0

适用于本地 MO2 的 BIOMES 1 与 Cathedral 3D Grass Library 组合。补丁从本地 BIOMES 资源复制 5 张图集到模型引用的 `textures/FloraOrientalis` 路径，并为 12 个缺少贴图的变体提供同种植物的基础 DDS。基础图保留透明通道，颜色可能与雪地、枯黄等变体不同。本补丁只处理主贴图，不替换法线、模型或插件。

在仓库根目录用 PowerShell 构建并校验：

```powershell
$mods = "$HOME/Desktop/games/+skyrim/MO2/mods"
python mods/grass-texture-fix/build.py $mods
python mods/grass-texture-fix/build.py $mods --verify
```

脚本只生成独立模组目录，遇到内容不同的目标文件会停止。首次安装时，在 MO2 左栏启用「草地材质修复-Grass Texture Fix」，优先级设为低于 BIOMES 和 Cathedral，以便今后安装的完整资源优先。关闭该模组即可撤销补丁。重启游戏后在原地点检查草叶的颜色和透明轮廓。
