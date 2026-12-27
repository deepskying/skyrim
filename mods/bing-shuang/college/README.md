# 冬堡篇 · 1.0.0 开发测试包

[永生之血](../story/Chapter-03.md) · [再度重逢](../../serana-enhancement/story/02-再度重逢.md)

本次只覆盖两章在学院交汇的阶段。石桥段结束瑟拉娜的自定义日志《再度重逢》，保留黎明守卫原版《预言》。冰霜仍是人类，保留三项调查。祭司获救后的请教目标是下阶段入口，尚无祭司问答、希格诺斯会面、转化仪式或时间法术。

## 安装与验证

- Skyrim SE 1.5.97、SKSE、Address Library、黎明守卫路线。三人路线配合冰霜本体、小屋 2.6.1、SeranaNocturne 与既有同行配置。五个模型引用小屋的纹理。安装 BingShuang-College-1.0.0.zip 为单独的 MO2 模组，BSCollege.esp 排在 BSHome.esp 和 SeranaNocturne.esp 后，启用 BSCollege.dll。无需替换旧插件或存档。仅开发构建，尚未实机验证。
- 先保留一个未加载本包的手动档。完整体验建议从小屋送别前开始。已有《共鸣冰晶》完成档可在室外集齐两位角色续接，已走远则略过回望。躲避战斗、结束其他场景、解除潜行，保持两人同行。请在石桥收尾前留档比对原版和自定义任务日志。
- 按原版方式进入学院。到藏书馆靠近乌拉格，听完介绍后，走至西南弧形书架，再沿西墙走至西北角。两个取书点由位置提示触发，资料为可阅读的 BOOK 记录。没有改动原版书架、地形或导航网格。交给冰霜后经过一个游戏小时，在中央圆桌旁重新集合。若同伴正在战斗或角色离开，回馆会合后等待续播。
- 用实际原版对白向乌拉格或其他知情者打听去向。已有线索时跳过重复调查。回到乌拉格身边听完嘱托，再出门到庭院。核对三组挽留分支、借书、石桥旁听和放慢脚步离开两种选择。当晚 20 点至次日 5 点，可在馆外与瑟拉娜单独交谈。原版《预言》完成后，可以带冰霜回来还书。
- 重点验证过场被打断后能否恢复、原版人物日程是否抢占、三张纸与两朵花的桌面高度、提前获得祭司线索时的日志交接。庭院伸手使用原版动作和视线表达，没有定制双人牵手动画。好感选择保存在本包的 BSCBondIce、BSCBondSerana，尚未跨模组消费。

## 制作

在本目录执行，使用工作区已有的 Creation Kit、xmake、VoiceStudio、FaceFX、Blender 和 PyNifly。record.py 使用原有本地冰霜 E2 与瑟拉娜 R3，乌拉格采用新设计的英文声线。已生成录音按角色与英文文本缓存，勿同时运行多份录音任务。

```powershell
D:/-dev-/VoiceStudio/environment/venv/Scripts/python.exe -u record.py
python -X utf8 check_audio.py
Push-Location ../native
xmake build -y -F bs00.lua BSCollege
Pop-Location
python -X utf8 pack.py
python -X utf8 verify_college.py
& ../../../reference/bow-tools/blender-4.5.13-windows-x64/blender.exe -b --python-exit-code 1 -P check_models.py
```

最终包位于 ../build/BingShuang-College-1.0.0.zip。../build/college 下的 Scholar、Soul、Flower、Book、Bridge 是从成品 WAV 拼接的试听，不含玩家选择、停顿演出与游戏环境音。另以 SSEDump64 -check 校验 BSCollege.esp。
