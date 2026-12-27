# CompanionCore · 同行框架 1.2.0

适用于 Skyrim SE 1.5.97、SKSE64、Address Library 与本工作区的 dev 配置。由旧版 BingShuang 切换时重新开档。旧存档与旧配置一并保留，切勿在新配置下覆盖旧存档。

## 安装边界

| MO2 包 | 插件和运行组件 | 职责 |
| --- | --- | --- |
| CompanionCore 1.2.0 | CompanionCore.esm、CompanionCore.dll、CompanionCore.pex、CSClaw.dll 与桥接脚本 | 通用服务及原版任务扩展共用的事件监听器 |
| Ice 3.2.0 | Ice.esp、IceReturn.esp、IceClaw.esp、BSHome.esp | 冰霜、家与母亲、归途、个人点评和小屋章节 |
| SeranaNocturne 1.2.0 | SeranaNocturne.esp、外观补丁、SeranaNocturneClaw.esp | 瑟拉娜本体增强、个人故事和个人点评 |
| CompanionStories 1.2.0 | CompanionStories.esp、CompanionStoriesClaw.esp、CompanionStoriesBlade.esp、BSCollege.esp | 双人互动、共同任务点评、冬堡交汇章节 |

两个角色包分别依赖 CompanionCore.esm。共同剧情依赖两个角色包。小屋的共鸣和守护场景仍与小屋任务共用脚本，可调用黎明守卫原版瑟拉娜。冬堡交汇任务仍由 BSCollege.esp 统一推进两条线，源码在 ../ice/college。保留分章插件的局部记录编号、语音归属和原模型材质目录。原版任务扩展共用的 CSClaw.dll 只打包一次，按已加载的章节启动。无需另装 BSWatch.dll 或 BSCollege.dll。

## 接口和验证

- 角色包在 SKSE/Plugins/CompanionCore 下提供独立 cfg。actor 行为插件名、十六进制引用编号和角色名。topics 行注册使用 0x1500 系列全局量的频道。camera 行为镜头请求和室内单元编号，当前镜头轨迹为小屋专用。
- CompanionCore.Resolve 查询已注册角色。React、Glance、Reset 提供听者表情、视线和恢复。说话表情与场景时间点由剧情包决定。冬堡篇有 163 句说话表情和 58 处听者反应。奥杜因前六章另有 533 句说话表情和 173 处听者反应，直接注视说话人。
- Acquire 和 Release 以频道编号申请和归还演出时段。小屋为 1，冬堡为 2。数字越小优先级越高，同级按等待顺序，当前场景不被新请求抢占。排队请求 2 秒未刷新即过期，持有者 12 秒未续期自动释放。读档后清理占用，运行中的章节重新申请。原生个人对白、同行点评通过 SceneOwner 让行，原有各自内部调度仍保留。
- Remember 与 Recall 使用存档全局量。槽位 1、2 分别记录小屋两人的选择，3、4 记录冬堡两人的选择，5 至 16 预留。数值表示分支，非统一好感度。记录与角色脚本的剧情进度并存。
- 在 SKSE 日志目录查看 CompanionCore.log。完整配置应注册 2 位角色和 2 个对白频道。控制台可用 `getglobalvalue CCSceneOwner` 查询占用，空闲值为 0。实测顺序建议为新档招募、地穴、出堡、两次回家、守护镜头、冬堡图书馆、石桥。特别检查战斗打断和读档后是否能恢复对白、镜头及头部朝向。

## 单独更新奥杜因主线

[第五、六章](../companion-stories/quests/03-blade.md) 的发行包使用 `python source/package.py --stories`。以四份上一版正式 ZIP 为底本，更新三个 Claw 插件、加入 CompanionStoriesBlade.esp和共用的剧情运行组件，保留角色包内其他脚本与 DLL。新旧版本分别见 package.py 的 VERSIONS 与 PREVIOUS。运行 `python source/story_refresh.py --preflight` 会逐项核对已安装的上版资源，确认前 1,104 句编号、文本、条件和录音未受影响。支持瑟拉娜个人线 1.1.1 与首发 1.0.0 的 dev 配置，其他构建请使用下方统一流程。`python source/story_refresh.py --after-exit` 预检并等待游戏和 MO2 退出。此入口在安装和复核中保留 dev 的瑟拉娜外观插件及 appearance 目录下的额外模型和贴图，保留的文件逐一比对。常规 `dev.py --check` 仍按标准外观比对，试装期间会报告外观差异。

## 统一构建

在本目录运行。构建使用本机已有的角色基础包、章节录音、生成头文件和原始开发树。输入版本见 source/package.py。原有带拼音名称的归档是转换输入，不要直接安装。补充新记录时需重新校验新增主文件所影响的 FormID、SEQ、组标签和资源路径。

```powershell
$env:PYTHONUTF8 = "1"
./build-native.ps1
Push-Location ../ice/home
python package.py
python verify.py
Pop-Location
Push-Location ../ice/college
python pack.py
python verify_college.py
Pop-Location
python source/package.py
python source/verify.py
python source/audit.py
```

确认每条命令成功。build 目录产出四份压缩包。首次从旧 dev 迁移时关闭游戏和 MO2，运行 `python source/dev.py --install`。已迁移的 dev 使用 `python source/dev.py --refresh` 仅替换四个主目录，保留补丁和当前加载顺序。重新打开 MO2 后运行 `python source/dev.py --check`。检查仅覆盖静态记录、文件与配置，不模拟游戏引擎。

回退时关闭游戏和 MO2。将本次新装的目录移至备份区，再从 MO2/CompanionCore-backups 对应时间目录还原旧模组目录至 mods 和三个列表文件至 profiles/dev。首次迁移涉及四个主目录及冰霜捏脸、发型轮换、PostHalloween 三个补丁。日常刷新只替换四个主目录。备份不包含存档。
