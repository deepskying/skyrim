"""Stable event IDs. Columns: title, minimum, condition, behaviour, cast, opposition, waves, hint."""
from pathlib import Path

CATEGORIES = [
    ('伏击', 20), ('追杀', 8), ('势力', 12), ('生态', 12), ('夜行', 8), ('旅人', 10),
    ('救援', 7), ('奇遇', 6), ('挑战', 5), ('灾潮', 3), ('天气', 5), ('后续', 4)]
GROUPS = [[0, 1, *range(6, 11)], list(range(11, 17)), [5, *range(17, 23)],
          list(range(23, 29)), list(range(29, 35)), [2, 3, *range(35, 41)],
          [4, *range(41, 46)], list(range(46, 51)), list(range(51, 55)),
          list(range(55, 59)), list(range(59, 62)), list(range(62, 65))]
MODES = 'legacy hunt battle wild talk rescue cache duel tide'.split()
CAST = dict(B='LCharBanditMelee1H', R='LCharBanditMissile', C='LCharBanditBoss',
            H='LCharHunter', W='EncWolf', F='EncWolfIce', T='EncTroll', A='EncBear',
            D='EncDeer', M='EncMammothWild', G='EncGiant01', S='EncSkeleton01Melee1H',
            N='LCharWarlockNecromancer', L='LCharWarlockBossNecro', V='LCharVampire',
            X='LvlWEAssassin', I='LCharSoldierImperialVoiceTypeMaleSoldier',
            O='LCharSoldierSonsVoiceTypeMaleNord', Y='LvlSilverhandMelee1H',
            U='EncWerewolf01', P='LCharForswornMelee1H', K='EncHorseSaddledBrown',
            Z='LCharBanditWizard', E='EncAtronachStorm', Q='EncDremoraMelee02',
            J='EncDremoraWarlock02', h='DLC1LvlDawnguardMelee1H_NoCrime',
            g='EncIceWraith', a='EncSabreCat', )
# "-" means unconditional or no cast. Every encounter owns at least one actor.
DATA = """
道路伏击 1 - legacy - - 0 -
拦路勒索 1 - legacy - - 0 -
真假问路 1 - legacy - - 0 -
危险提醒 1 - legacy - - 0 -
路人求援 1 - legacy - - 0 -
强盗与狼群 1 - legacy - - 0 -
两翼包抄 5 - hunt BB RR 1 路旁两侧传来弓弦绷紧的声音。
诱敌深入 5 - hunt B BRB 1 一个探子转身就跑。远处还有脚印。
伪装伤员 3 - talk B BR 1 伤员：扶我一把……我的腿动不了了。
身后追兵 3 - hunt BRB - 0 身后传来急促的脚步。
箭雨伏击 7 - hunt RR BB 1 树影间闪过一线寒光。
赏金猎人 1 bounty hunt H - 0 猎人亮出了当地的通缉令。
强盗寻仇 5 grudge hunt CBR - 0 他们认出了你，叫嚷着要为同伙偿命。
夜行刺客 8 night hunt X - 0 黑暗中传来匕首出鞘的轻响。
吸血鬼猎人 8 vampire hunt hh - 0 猎人闻到了你身上的血腥气。
受雇追捕 8 - hunt CRB - 0 佣兵手里有一份画着你面容的委托。
连环追杀 10 contract hunt CBR BB 1 第二队佣兵循着踪迹找来了。
军团遭遇战 5 - battle III OOO 0 两面军旗在路口相撞。
劫掠商队 3 - battle HHK BRB 0 驮马受惊，护卫正挡在货物前。
银手围猎 10 - battle YYY U 0 银手围住了一头狼人。
猎夜 10 night battle hh VV 0 吸血鬼与黎明守卫正在交锋。
瑞驰劫道 5 reach battle HH PPP 0 弃誓者截住了一队旅人。
领地之争 10 - battle A WWW 0 两群野兽争夺着这片猎场。
狼群围猎 1 - battle WW DD 0 鹿群正从狼口逃生。
护幼 8 - wild AA - 0 一头母熊护着幼崽，正盯着你。
巨兽迁徙 18 plains wild MMG - 0 象群正在穿越道路。给它们留出空间。
捕食现场 8 - wild aH - 0 剑齿虎守着一具尸体。
领地警告 10 - wild T - 0 巨魔捶打地面。再靠近就危险了。
负伤猛兽 6 - wild A - 0 血迹一路延伸到负伤的熊身旁。
雾中人影 1 night wild H - 0 苍白的人影在路边若隐若现。
亡灵行军 5 night hunt SSSS - 0 盔甲与骨头碰撞的声音越来越近。
吸血鬼盛宴 8 night battle HH VV 0 有人正被拖向黑暗深处。
黑暗仪式 8 night tide NN SS 2 死灵法师正在吟唱。击倒施术者可以打断仪式。
午夜狼嚎 3 midnight tide WW WW 2 远处的狼群正在回应这声长嚎。
幽灵引路 5 night wild H SS 1 一道幽影向你招手，随即飘向路边。
流浪药商 1 - talk H - 0 药商：两瓶小型治疗药水，收你四十枚金币。
驮马商队 1 - talk HHKK - 0 商队管事：这匹马驮的是宝石。一颗石榴石八十枚金币。
受伤旅人 1 - talk H - 0 旅人：有小型治疗药水吗？我用石榴石和你换。
同行一程 1 - talk H - 0 旅人：让我跟你走一段好吗？过了这段山路我就安全了。
吟游诗人 1 - talk H - 0 诗人：想听听最近路上的传闻吗？
宝石收藏家 1 - talk H - 0 收藏家：我愿出一百六十枚金币收一颗石榴石。
短途护送 3 - rescue HH BB 1 商人：陪我们走过前面这段险路，事成付你一百五十金币。
解救俘虏 3 - battle H BB 0 强盗押着一个被绑住的俘虏。
伤员守卫 3 - rescue H BW 1 伤员：我走不动了。替我挡住他们，我一定报答你。
围困突围 5 - battle HH WWWW 0 狼群切断了旅人的退路。
掩护撤离 8 - rescue HH BR 3 旅人：敌人还有三队！请帮我们守住退路。
可疑宝箱 1 - cache B BB 1 一个空荡荡的营地，箱子旁留着新鲜脚印。
最后的遗书 1 - cache H - 0 冒险者攥着一份雪漫藏宝图。
旅途祭坛 1 - talk H - 0 守坛人：献上一颗石榴石，换取一次旅途祝福。
携宝逃兵 5 - hunt B - 0 一个背着沉重钱袋的逃兵回头看了一眼。
失散的货队 3 - cache HK WW 1 翻落的货箱旁还有一匹受惊的马。
流浪剑客 3 - duel B - 0 剑客：切磋一场？谁先重伤谁认输。兵刃无眼。
法术较量 6 - duel Z - 0 法师：愿意试试我的法术吗？重伤时停战，仍有丧命风险。
悬赏逃犯 6 - hunt C - 0 通缉令上的逃犯正带着赃款潜逃。
山林霸主 15 - hunt T - 0 巨大的脚印旁满是折断的武器。
兽潮 12 - tide WWW WWa 3 林中的野兽正在成群冲出。
亡灵灾潮 15 - tide L SS 4 击倒死灵法师，阻止更多骷髅爬出地面。
强盗军团 15 - tide CBR BBR 3 强盗首领吹响了集结号。
魔族裂隙 20 - tide J QQ 3 一道裂隙正在张开。杀死施法者才能关闭它。
暴雪猎手 10 snow hunt FFg - 0 暴雪里有几双眼睛正盯着你。
雷暴元素 18 storm hunt E - 0 雷霆在地面聚成了形体。
浓雾伏兵 5 fog hunt BRB - 0 雾里有压低的说话声。
血债 8 revenge hunt CR BB 1 逃兵带人回来了。首领还在后面。
故人重逢 1 merchant talk H - 0 商人：上次多亏了你。两瓶治疗药只收二十金币，另外还有一份谢礼。
未竟之仪 8 curse tide SS SS 2 那晚放过的亡灵已经追上了你。
"""
EVENTS = [line.split() for line in DATA.strip().splitlines()]
BUTTONS = {8:'上前搀扶',35:'买下药水',36:'买下宝石',37:'递给他药水',38:'一起走',39:'听听看',
           40:'出售宝石',41:'护送',43:'守住这里',45:'掩护他们',48:'献上宝石',
           51:'接受挑战',52:'接受挑战',63:'买下药水'}


CONDITIONS = '- bounty grudge night vampire contract reach plains midnight snow storm fog revenge merchant curse'.split()
WEATHER = {'Fog': ['SkyrimFog', 'SkyrimFogVT', 'SkyrimFogFF', 'SkyrimFogRE', 'SkyrimFogCO',
                   'SkyrimFogMA', 'RiftenOvercastFog', 'KarthspireRedoubtFog'],
           'Storm': ['SkyrimStormRain', 'SkyrimStormRainTU', 'SkyrimStormRainFF'],
           'Snow': ['SkyrimStormSnow']}
ROOT = Path(__file__).resolve().parents[1]

def compile_book(actors, weather):
    assert sorted(sum(GROUPS, [])) == list(range(len(EVENTS)))
    assert sum(w for _, w in CATEGORIES) == 100
    src = ['Scriptname WEBook Hidden', '', 'Int[] Function Plan(Int id) Global',
           '    Int[] p = new Int[16]']
    doc = ['# 野外遭遇事件目录', '', '编号用于控制台测试。等级和条件仅约束自然调度。权重按类别分配。', '',
           '|编号|类别|场景|最低等级|额外条件|行为|后援波数|','|---:|---|---|---:|---|---|---:|']
    for i, (name, level, cond, mode, a, b, waves, hint) in enumerate(EVENTS):
        assert len(a) <= 6 and len(b) <= 6 and 0 <= int(waves) <= 4
        assert (i in BUTTONS) == (mode in ('talk','duel','rescue'))
        cat = next(j for j,g in enumerate(GROUPS) if i in g)
        doc.append(f'|{i}|{CATEGORIES[cat][0]}|{name}|{level}|{COND_NAMES[CONDITIONS.index(cond)]}|{MODE_NAMES[MODES.index(mode)]}|{waves}|')
        if i < 6:
            continue
        src.append(f'    {"If" if i==6 else "ElseIf"} id == {i}')
        values = {0: MODES.index(mode), 1: len(a), 2: len(b.strip('-')), 3: int(waves)}
        for start, team in [(4,a),(10,b)]:
            for offset, key in enumerate(team.strip('-')):
                values[start+offset] = actors[CAST[key]]
        src.extend(f'        p[{k}] = {v}' for k,v in values.items() if v)
    src.extend(['    EndIf','    Return p','EndFunction','',
                'String Function Hint(Int id) Global'])
    for i,row in enumerate(EVENTS[6:],6):
        src.extend([f'    {"If" if i==6 else "ElseIf"} id == {i}',f'        Return "{row[-1]}"'])
    src.extend(['    EndIf','    Return ""','EndFunction',''])
    for key, names in WEATHER.items():
        src.extend([f'Bool Function Is{key}(Int formID) Global',
                    '    Return ' + ' || '.join(f'formID == {weather[n]}' for n in names),'EndFunction',''])
    # Give each eligible category its full weight, independently of the number
    # of scenarios in it. Within a category keep one weighted reservoir sample.
    src.extend(['Int Function Choose(Int level, Bool mounted, Bool[] ok, Bool[] off, Int[] recent, Int region) Global',
                '    Int chosen = -1', '    Int total = 0', '    Int localWeight',
                '    Int pick', '    Int weight'])
    for j,group in enumerate(GROUPS):
        src.extend([f'    If !off[{j}]','        localWeight = 0'])
        for i in group:
            _,level,cond,mode,*_ = EVENTS[i]
            check = f'level >= {level}'
            if cond != '-':
                check += f' && ok[{CONDITIONS.index(cond)}]'
            if mode in ('talk','rescue','duel') or i in (1,2,3,4):
                check += ' && !mounted'
            src.extend([f'        If {check}', '            weight = 4'])
            if i in REGION_BIAS:
                src.extend([f'            If region == {REGION_BIAS[i]}','                weight = 8','            EndIf'])
            src.extend([f'            If recent.Find({i}) >= 0','                weight = 1','            EndIf',
                        '            localWeight += weight', '            If Utility.RandomInt(1, localWeight) <= weight',
                        f'                pick = {i}','            EndIf','        EndIf'])
        w = CATEGORIES[j][1]
        src.extend(['        If localWeight > 0', f'            total += {w}',
                    f'            If Utility.RandomInt(1, total) <= {w}', '                chosen = pick',
                    '            EndIf','        EndIf','    EndIf'])
    src.extend(['    Return chosen','EndFunction',''])
    dest = ROOT / 'build/generated'
    dest.mkdir(parents=True, exist_ok=True)
    (dest/'WEBook.psc').write_text('\n'.join(src), encoding='utf-8-sig')
    (ROOT/'docs/events.md').write_text('\n'.join(doc)+'\n', encoding='utf8')

REGION_BIAS = {6:1,10:2,18:1,23:2,24:2,25:1,26:2,27:3,28:3,30:3,36:1,44:2,54:3,55:1}
COND_NAMES = '通用 当地有悬赏 强盗积怨 夜间 玩家为吸血鬼 雇佣兵后续 瑞驰 平原或雪原 午夜 暴雪 雷暴 雾天 复仇后续 商人后续 仪式后续'.split()
MODE_NAMES = '原有事件 伏击 双方交战 观察 对话 救援 搜索 决斗 分波'.split()
