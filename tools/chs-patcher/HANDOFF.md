# 汉化任务续办清单

用户已明确授权“开始”汉化。用户要求上下文不足时总结待办，由用户开启新窗口继续；当前完成了首批安装，整体任务未完成。不要将本文件当成等待再次授权的要求。

## 已完成且已安装

- 工程：`C:\Users\linos\Desktop\github\skyrim`
- MO2：`C:\Users\linos\Desktop\games\+skyrim\MO2`
- 当前配置：`-std-`；初始启用 1,301 个模组、888 个插件，汉化覆盖启用后增加一个左侧模组，插件数量不变。
- `skyrim.ini` 的 `sLanguage=ENGLISH` 保持不变，因此菜单使用 `_english.txt` 文件名承载中文。
- 覆盖目录：`MO2/mods/汉化补全-启用模组简体中文-Mod CHS`，版本 **1.0.0**。
- 185 个插件 / 10,800 个字段，11 份菜单 / 860 项；安装清单和实际生效覆盖均复核通过。
- 源模组、`plugins.txt`、`loadorder.txt` 未改。仅 `modlist.txt` 增加了最高优先级的已启用汉化模组。
- 本轮检测范围内，Immersive Armors、Witchy Accessory Pack、Luxury Collection、More Colorful Critters、General Stores、Witchy Fantasy、Witchy Fashion Cloudy Bling 的非内部候选余数为零。
- TrueHUD、TDM、Precision 的松散英文菜单检测项余数为零。
- 保留了用户所有已有仓库修改，没有提交或暂存代码。
- 未进行游戏内实测。

## 先读这些报告，不必重做已完成的翻译

均在 `output/chs-patcher/`：

- `audit.json`：原始来源路径、哈希、候选条目及建议译文。
- `glossary.json`：从原版英文 BSA、已安装中文字串及启用模组的相同记录提取的译文。
- `plan.json`：本次已实施的逐字段原文/译文及匹配方式。
- `manifest.json`：185 个原插件与汉化副本的哈希，以及菜单来源。
- `installed.json`：安装位置与备份位置。
- `verification.json`：最终 PASS，确认仅文本变化、原文件未变、插件顺序未变、有效覆盖正确。
- `remaining.json`：剩余候选，继续以此为入口。

安装前备份：`MO2/chs-patcher-backups/20261207-193617/`。停用覆盖模组即可回滚。

## 下一步

1. 继续核实 `remaining.json`。剩余 **11,242** 个插件字段是原始疑似项，包含 **7,165** 个“非内部且非局部语言化”候选；仍可能有隐藏效果、辅助种族、测试对象和保留的专名，不能宣称这些全是玩家会看到的英文。
2. 优先补剧情和书信：`Encounters of Skyrim.esp`（非内部候选 1,193）、`EMCompViljaSkyrim.esp`（479）、`MoreBanditCamps.esp`（276）、`Civil War Lines Expansion.esp`（268）、`SkyrimsGotTalent-Bards.esp`（140）。读完整原文后翻译，保留字体标签、分页符、占位符、游戏数值与剧情含义。
3. `Skyrim Misc Fixes Pack.esp` 还有481个非内部候选，先排除辅助魔法名称和隐藏描述，再补真正可见的名称/说明。NPC Spell Variance、StormLightning、B&B 等也有大量内部名称，需按记录标记和用途分类，勿为了消除英文盲目翻译编辑器标识符。
4. 剩余松散菜单 **1,078** 项：AIM FIX 308、Crafting Inventory Extender 208、PC Head Tracking 165、Better Third Person Selection 147、Expressive Facegen Morphs 83、3BBB 69、COCO3BBB 26，其余为灯光、人际关系、RaceMenu 等少量条目。上述数字会随继续翻译变化，以 JSON 为准。
5. 继续检查插件之外的遗漏：BSA 中的翻译文件、PEX 中的显示字符串、SWF、网页/原生界面的硬编码提示，以及中文条目中夹杂的英文。本次没有全量处理这些部分。
6. 生成可供实测的后续版本，重点验证 MCM 菜单、物品名称、书籍排版、任务日志及字幕。

## 继续构建的注意事项

工具位于 `tools/chs-patcher/`，读取该目录 README。现有 `audit.py` 明确排除本工具自己的覆盖目录，可重新扫描下层原始来源，不会把本次中文误当作翻译来源。

`build.py --install` 当前只允许首次安装，会拒绝已存在目标目录。下一版应实现安全升级：校验当前安装清单、备份旧覆盖目录，检查原来源是否更新；在独立暂存目录完整构建并验证后，再替换覆盖目录，不要改变其他模组的优先级或覆盖用户新增内容。按需要把工具和模组版本更新为1.0.1或更合适的版本。不要直接删除现有安装目录绕过保护。

构建器按计划哈希写到 `output/chs-patcher/packages/<hash>/`；已有相同暂存目录会拒绝覆盖。旧的 `output/chs-patcher/package/` 是安装前的中间验证包，不是当前安装来源，不应使用它部署。

安全检查已经包含全量逐字段比较：FormID、master表、脚本、模型路径、数值、非文本字段及记录头元数据不允许变化。保留这些验证；不要通过原始字节搜索替换或任意整数重映射制作翻译补丁。

若再次提交代码，遵守用户的“视情况更新版本号”。用户没有要求提交，本次也没有提交。
