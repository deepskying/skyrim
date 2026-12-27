"""Constrained translation templates for repetitive TrueHUD labels/tooltips."""
import re

def translate(source):
    names = {'health': '生命', 'magicka': '魔法', 'stamina': '耐力', 'special': '特殊'}
    m = re.fullmatch(r'The color of the (phantom )?(health|magicka|stamina|special) (bar|bar background|bar flash|penalty bar)( \(Survival mode\))?\.', source)
    if m:
        kind = {'bar': '条', 'bar background': '条背景', 'bar flash': '条闪烁', 'penalty bar': '惩罚条'}[m[3]]
        return ('生存模式下' if m[4] else '') + names[m[2]] + ('变化残影' if m[1] else '') + kind + '的颜色。'
    m = re.fullmatch(r'Set the ([XY]) axis position of the (health bar|magicka bar|stamina bar|enchantment charge meter|recent loot widget)\. \(0 - (left edge|top) of the screen, 1 - (right edge|bottom) of the screen\)\.', source)
    if m:
        noun = {'health bar':'生命条', 'magicka bar':'魔法条', 'stamina bar':'耐力条',
                'enchantment charge meter':'附魔充能条', 'recent loot widget':'最近获得物品控件'}[m[2]]
        edges = '左，1为右' if m[1] == 'X' else '上，1为下'
        return f'设置{noun}的{m[1]}轴位置，0为屏幕{edges}。'
    # Only short labels made entirely from these reviewed terms are composed.
    if len(source) > 85 or any(c in source for c in '.!?:\'<>'):
        return None
    terms = {'Actor Info Bars':'角色信息条', 'Boss Bars':'首领血条', 'Boss Bar':'首领血条',
             'Player Widget':'玩家状态控件', 'Recent Loot':'最近获得物品', 'Info Bar':'信息条',
             'Special Bar':'特殊条', 'Special Bars':'特殊条', 'Health Bar':'生命条',
             'Magicka Bar':'魔法条', 'Stamina Bar':'耐力条', 'Enchantment Meter':'附魔充能条',
             'Phantom Bars':'变化残影条', 'Phantom Color':'变化残影颜色', 'Background Color':'背景颜色',
             'Penalty Color':'惩罚颜色', 'Flash Color':'闪烁颜色', 'Default Color':'默认颜色',
             'Weaker Color':'较弱目标颜色', 'Stronger Color':'较强目标颜色', 'Teammate Color':'队友颜色',
             'General Settings':'通用设置', 'Display Criteria':'显示条件', 'Alignment Settings':'对齐设置',
             'Miscellaneous Settings':'其他设置', 'Display Settings':'显示设置', 'Color Bar Outline by Difficulty':'按难度着色边框',
             'Difficulty Level Threshold':'难度等级差阈值', 'Indicator Mode':'指示器模式',
             'Damage Counter Alignment':'伤害计数对齐', 'Damage Counter Duration':'伤害计数时长',
             'Damage Counter':'伤害计数', 'Bar Fill Direction':'条填充方向', 'Fill Direction':'填充方向',
             'Resources Width':'资源条宽度', 'Resource Bars Alignment':'资源条对齐',
             'Target Resources Width':'目标资源条宽度', 'Target Width':'目标血条宽度',
             'Bar Width':'条宽度', 'Minimum Bar Width':'条最小宽度', 'Maximum Bar Width':'条最大宽度',
             'Display Special Bar':'显示特殊条', 'Special Bars Control':'特殊条控制权',
             'Display Phantom Bar for Special Bar':'显示特殊条变化残影', 'Display Phantom Bars':'显示变化残影条',
             'Display Resources':'显示资源条', 'Display Name':'显示名称', 'Display Indicator':'显示指示器',
             'Display Health':'显示生命', 'Display Magicka':'显示魔法', 'Display Stamina':'显示耐力',
             'Display Shout Indicator':'显示龙吼冷却', 'Display Mount Stamina':'显示坐骑耐力',
             'Display Enchantment Charge Meter':'显示附魔充能条', 'Hide vanilla bars':'隐藏原版状态条',
             'Force hide vanilla bars':'强制隐藏原版状态条', 'Combine Widget':'合并控件',
             'Scale Bars':'按属性缩放状态条', 'Name Alignment':'名称对齐', 'Scale With Distance':'随距离缩放',
             'Max Boss Bars':'首领血条数量上限', 'Modify HUD':'调整界面',
             'Multiple Bars Offset':'多条血条间距', 'Multiple Bars Stack Direction':'多条血条堆叠方向',
             'Display Shout Widget With Compass Hidden':'隐藏罗盘时显示龙吼控件',
             'Uses HUD Opacity':'使用界面不透明度', 'Use HUD Opacity':'使用界面不透明度',
             'Hide Vanilla Message':'隐藏原版物品提示', 'Hide In Inventory Menus':'物品菜单中隐藏',
             'Hide In Crafting Menus':'制造菜单中隐藏', 'Max Loot Message Count':'物品提示数量上限',
             'Loot Message Duration':'物品提示时长', 'Loot Message Stack Direction':'物品提示堆叠方向',
             'Scale Mult':'缩放倍率', 'Anchor X':'X轴锚点', 'Anchor Y':'Y轴锚点', 'Offset Z':'Z轴偏移',
             'Enable':'启用', 'Enable Recent Loot Widget':'启用最近获得物品控件',
             'Display Damage Counter':'显示伤害计数', 'Miscellaneous Colors':'其他颜色',
             'Display for Hostiles':'对敌人显示', 'Display for Teammates':'对队友显示',
             'Display for Others':'对其他角色显示', 'Display Resources for Target':'对当前目标显示资源条',
             'Display Resources for Hostiles':'对敌人显示资源条', 'Display Resources for Teammates':'对队友显示资源条',
             'Display Resources for Others':'对其他角色显示资源条', 'for Target':'对当前目标',
             'for Hostiles':'对敌人', 'for Teammates':'对队友', 'for Others':'对其他角色',
             'Settings':'设置', 'Colors':'颜色', 'Color':'颜色', 'Outline':'边框',
             'Scale':'缩放', 'Opacity':'不透明度', 'Width':'宽度', 'Anchor':'锚点', 'Duration':'时长'}
    pattern = re.compile('|'.join(re.escape(t) for t in sorted(terms, key=len, reverse=True)), re.I)
    lowered = {k.casefold(): v for k, v in terms.items()}
    result = pattern.sub(lambda m: lowered[m[0].casefold()], source)
    if re.search('[A-Za-z]', re.sub('[XYZ]', '', result)):
        return None
    return re.sub(r'(?<=[\u3400-\u9fff]) +(?=[\u3400-\u9fff])', '', result)
