# 第四章 · 约根·唤风号角

[主线清单](03-main.md) · [第三章](03-ascent.md) · [三人对白](../source/horn.txt) · [冰霜独处](../../ice/story/Horn.txt) · [瑟拉娜独处](../../serana-enhancement/story/Horn.txt)

本章跟随 MQ105Ustengrav。CS742–990 为三人版，CS991–1047 为冰霜，CS1048–1104 为瑟拉娜。共 363 句随从英文配音和中文字幕。140 个龙裔选项入口包含同题的不同阵容。带竖线的场景标题为玩家选项，找首句的说话人交谈。

## 试玩顺序

1. 接到号角委托后在野外同行。一起见过荒瀑古坟的门和词墙、谈过龙石，才有龙爪旧事。进炙燃墓后留意入口的交战，等安全再问死灵魔法。只有此前谈过鲜血虹吸才能追问上次的魔法话题。
2. 在深处靠近石柱，放慢脚步，等同伴赶上。石柱根据原版触发区坐标判断。高吼峰冲刺、见过虚化、谈过急停各有单独条件。在门前实际施放旋风冲刺，三秒内抵达另一侧再会合。观察出发的同伴才能点评。另测多次施放、正常跑过和同伴落后。
3. 走过火焰石板后，在墓外安全停留。第三章完成过手指教学才有石子的回访。冻住机关只是设想。门、陷阱和随从寻路仍用原版机制。
4. 到石手旁等对白，阅读纸条，再主动分享消息。选择落款和猜测。三人都在取纸条现场时，可在墓里说「至少我还有两位真正的朋友」。去河木镇，曾一起进过旅店才能提前讨论楼梯。没去过则在听见店主说明后再问。
5. 在旅店拿到号角后，等原版对白空隙再谈戴尔芬。缺席者可通过转述知情。可先跟戴尔芬去凯娜之林，回来再上山。瑟拉娜亲历新委托后，在前往龙冢前单独休息，有关于别人替你安排去处的对话。
6. 回山路上试「四百三十七」，仅上次亲自报错数字才有选项。第三个字依赖同伴在场时 WordDah 由未知变为已知。正式致敬依赖号角任务阶段 60 在大厅的见证。出门后，冰霜的白漫对比需要亲历领主差遣，认识时间要有龙被击杀前的同行记录。
7. 完成致敬后，在高吼峰以外休息。若三人曾在墓中说过朋友、共同见证致敬、有过信任对话或教学等经历，并一起睡醒过，停步等待「真正的朋友」。不写入恋爱或统一好感度。冰霜独处时可以讨论学无可学之后想做什么，未预设义母结局。
8. 事后才加入且没有墓穴、纸条、转述或归还现场记录的同伴可听龙裔讲述。对照读档、换队、进入战斗、高优先级个人剧情和错过现场。检查 SKSE/CSClaw.log 的 Claw heard 记录和视线恢复。站位、演出时序、口型观感及不同任务修补模组仍需实机确认。

## 构建和发布

- 在 companion-stories 下运行 VoiceStudio Python 的 `source/takes.py --horn` 和 `source/claw_pack.py --preview --horn`。build/Horn 的 CCG、CCI、CCS 各有 MP3、双语 SRT 和 CSV，试听按剧本顺序并列互斥版本。
- 运行 `python source/claw_pack.py --header`，在 native 下以 `xmake build -y CSClaw` 构建。MSVC 以 C++20、/utf-8、/EHsc、/I..\build 编译并运行 tests 下的 claw、rising、ascent、horn 与 magic。回上级运行 `python source/claw_pack.py`。
- 第四章沿用前三章实际占用的记录，未使用的编号按插件分别分配。普通对白用两条记录，玩家选项另需两条。共同插件余 199 个位置，后续长章节另开插件。SKSE 记录版本 4 读取前三代布局，不补记安装前未知的经历。
- build/Claw 下 0.8.0 为内部构建输入。安装使用[同行框架](../../companion-core/README.md)的四包构建流程。勿运行旧版 claw_install.py。用 `python source/package.py --stories` 后运行 `python source/verify.py`、`python source/audit.py` 和 `python source/story_refresh.py --preflight`。四包版本为 CompanionCore 1.1.0、Ice 3.1.0、SeranaNocturne 1.1.1 和 CompanionStories 1.1.0。保留瑟拉娜 1.1.0 已发布的个人线更新。确认上版 dev 一致后用 `python source/story_refresh.py --after-exit` 等待离线刷新。保留升级前的游戏和 SKSE 存档。
