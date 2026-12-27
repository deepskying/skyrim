# 冰霜发型轮换（Ice 3.1.1）

冰霜本体内置 28 款白色发型、脚本和 `BSHairWardrobe.esp`。MO2 左侧只启用冰霜本体，右侧保留 `Ice.esp` 和 `BSHairWardrobe.esp` 的原有顺序。无需瑟拉娜或试发型插件。服装中的 Angelw 留作回退。其他装备占用第 31 槽时暂停更换。

- `set BSHairStyle to 367` 固定 Anchor。换用下列编号可试其他发型。
- `set BSHairStyle to 0` 恢复默认 Angelw。
- `set BSHairStyle to -1` 恢复随机轮换。招募后按游戏时间早上七点划分日期，避开战斗、剧情场景、交谈、骑乘和玩家正面可见的时机。

关闭控制台后等几秒。检查换装、跨门和读档后造型是否正确，以及外部头盔能否优先显示。升级前保留存档。

| 类型 | ice 预设编号 |
| --- | --- |
| SMP | 67 Chain Reaction、150 Moonrise、367 Anchor、369 Angel、398 Bella |
| 静态 | 52、60、62、95、117、192、198、209、226、231、242、243、247、257、264、275、282、284、300、342、348、388、460 |

在项目 Python 环境执行 `python packaging/ice_wardrobe.py`。构建时复用瑟拉娜目录下的离线转换工具，读取本机 ice 预设与当前 dev 的模型、贴图和物理配置，输出私用包到 build。SMP 款按同名造型匹配，与静态原款的长度和贴合度可能不同。压缩包内 docs/BSHairWardrobe.tsv 记录源插件、资源和编号。
