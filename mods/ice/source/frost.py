"""Skyrim SE spell records for the follower skills and single-actor payloads."""

import struct as st

# kind, localized name, actor value, archetype, flags
EFFECTS = [
    ("Halo", "寒霜之环", -1, 1, 0xC00),
    ("Orbit", "寒冰之泳", -1, 1, 0xC00),
    ("Breath", "冰冻之息", -1, 1, 0xC00),
    ("Health", "霜蚀", 24, 0, 0x8A05),
    ("Stamina", "寒疲", 26, 0, 0x8A05),
    ("Slow", "霜迟", 30, 0, 0x8807),
    ("Freeze", "冰封", 53, 21, 0x8C07),
    ("Recoil", "冰川冲击", -1, 33, 0x8A05),
    ("LanceCast", "极寒冰枪", -1, 1, 0xC00),
    ("RainCast", "冰晶暴雨", -1, 1, 0xC00),
    ("RidgeCast", "冰川突刺", -1, 1, 0xC00),
]
# Index order is shared with native/src/main.cpp. All EFIT areas are zero.
SPELLS = [
    (
        "Halo",
        "寒霜之环",
        100,
        [(0, 0, 60)],
        "冷雾环绕自身60秒，持续侵蚀12米内敌人的生命与体力，减速40%。离开范围后停止侵蚀。",
    ),
    (
        "Orbit",
        "寒冰之泳",
        120,
        [(1, 0, 60)],
        "六枚冰锥化作双翼，自动追击敌人，每枚造成85点伤害，每秒补充一枚，持续60秒。",
    ),
    (
        "Breath",
        "冰冻之息",
        80,
        [(2, 0, 1)],
        "近身释放180点冰霜冲击，冻结敌人，回复三枚冰锥。",
    ),
    ("Pulse", "寒霜之环·霜蚀", 0, [(22, 35, 1)], ""),
    ("Spike", "寒冰之泳·冰锥", 0, [(3, 85, 0)], ""),
    ("Nova", "冰冻之息·冲击", 0, [(3, 180, 0)], ""),
    ("Chill", "霜迟", 0, [(5, 40, 1)], ""),
    ("DeepChill", "深寒", 0, [(5, 50, 5)], ""),
    ("Bind", "寒霜印记·凝结", 0, [(6, 0, 1)], ""),
    ("Lock", "冰冻之息·冰封", 0, [(6, 0, 3)], ""),
    ("Lance", "极寒冰枪", 0, [(3, 350, 0)], ""),
    ("Rain", "冰晶暴雨", 0, [(3, 45, 0)], ""),
    ("Ridge", "冰川突刺", 0, [(3, 180, 0)], ""),
    ("Shatter", "碎冰", 0, [(3, 120, 0)], ""),
    ("Recoil", "冰川冲击", 0, [(7, 0.75, 0)], ""),
    ("Resonance", "冰晶共鸣", 0, [(3, 1, 0)], ""),
    (
        "LanceCast",
        "极寒冰枪",
        0,
        [(8, 0, 1)],
        "向远敌发射冰枪，造成350点伤害。冰锥充足时消耗两枚追击。冷却8秒。",
    ),
    (
        "RainCast",
        "冰晶暴雨",
        0,
        [(9, 0, 6)],
        "冰晶覆盖敌群6秒，范围内的敌人每秒受到45点伤害。冷却25秒。",
    ),
    (
        "RidgeCast",
        "冰川突刺",
        0,
        [(10, 0, 1)],
        "沿地面升起冰刺，对沿途敌人造成180点伤害并尝试使其踉跄。冷却15秒。",
    ),
    ("Fatigue", "寒霜之环·寒疲", 0, [(23, 50, 1)], ""),
]
BLOOD = [
    ("Drain", "鲜血汲取", 3, "每秒汲取45点生命，持续3秒。完成后补充两枚绯红冰晶。"),
    ("Thorn", "血茨穿刺", 1, "血刺造成200点伤害，随后每秒流血20点，持续5秒。"),
    ("Circle", "猩红之环", 20, "持续20秒，每秒汲取周围敌人30点生命。"),
    ("Boil", "鲜血沸腾", 1, "引爆目标周围的鲜血，造成250至500点伤害，敌人生命越低伤害越高。"),
    ("Bats", "蝠群遁影", 2, "近身受威胁时化为蝠群，短暂虚化并撤离。"),
    ("Moon", "血月降临", 15, "在敌群上空召唤血月，降下15秒血雨，强化血族魔法。"),
    ("Awaken", "血族觉醒", 20, "血能满时觉醒20秒，展开血翼并强化血族魔法。"),
    ("Rebirth", "不死血脉", 3, "濒死时虚化3秒，恢复40%最大生命。"),
]
for key, title, duration, desc in BLOOD:
    SPELLS.append((key, title, 0, [(len(EFFECTS), 0, duration)], desc))
    EFFECTS.append((key, title, -1, 1, 0xC00))
EFFECTS.extend([
    ("BloodHit", "血蚀", 24, 0, 0x8A05),
    ("Leech", "吸血", 24, 4, 0x8A05),
    ("Mist", "血雾虚化", -1, 41, 0xC00),
    # Duration-bearing value modifiers. Keep instant hits and their IDs unchanged.
    ("RingLife", "寒霜侵蚀", 24, 0, 0x8805),
    ("RingFatigue", "寒霜耗竭", 26, 0, 0x8805),
    ("RingBonus", "寒霜共鸣", 24, 0, 0x8805),
])
SPELLS.extend([
    ("BloodHit", "血蚀", 0, [(19, 1, 0)], ""),
    ("Leech", "吸血", 0, [(20, 1, 0)], ""),
    ("Escape", "蝠影虚化", 0, [(21, 0, 2)], ""),
    ("Mist", "血雾虚化", 0, [(21, 0, 3)], ""),
    ("RingBonus", "寒霜之环·共鸣", 0, [(24, 7, 1)], ""),
])
# The NPC learns only self-casts. Target damage remains private to the scheduler.
SKILLS = (0x950, 0x951, 0x952, 0x960, 0x961, 0x962, *range(0x964, 0x96C))
SELF = (*SKILLS, 0x96E, 0x96F)
FORMS = set(range(0x930, 0x930 + len(EFFECTS))) | set(range(0x950, 0x950 + len(SPELLS)))


def emit(groups, local, record, sub, p, z):
    for i, (name, title, av, arch, flags) in enumerate(EFFECTS):
        self_cast = arch in (1, 41)
        data = bytearray(152)
        st.pack_into("<IfIii", data, 0, flags, 0.0, 0, -1, -1 if self_cast or name in ("BloodHit", "Leech") else 43)
        if name == "Slow":
            st.pack_into("<I", data, 32, 0x435A3)  # Skyrim.esm FrostShortFXShader
        st.pack_into("<Ii", data, 64, arch, av)
        st.pack_into("<IIi", data, 80, 1, 0 if self_cast else 3, -1)
        body = (
            sub("EDID", z("BingShuangEffect" + name))
            + sub("FULL", z(title))
            + sub("DATA", data)
            + sub("DNAM", z(""))
        )
        groups["MGEF"].append(record("MGEF", local + 0x930 + i, 0, body))
    for i, (name, title, cost, effects, desc) in enumerate(SPELLS):
        # The scheduler spends the cost once. No area, native projectile or explosion.
        spit = st.pack(
            "<IIIfIIIfI", cost, 1, 0, 0.0, 1, 0 if 0x950 + i in SELF else 3, 0, 0.0, 0
        )
        body = (
            sub("EDID", z("BingShuangSpell" + name))
            + sub("OBND", bytes(12))
            + sub("FULL", z(title))
            + sub("ETYP", p(0x13F45))
            + sub("DESC", z(desc))
            + sub("SPIT", spit)
        )
        for effect, mag, duration in effects:
            body += sub("EFID", p(local + 0x930 + effect)) + sub(
                "EFIT", st.pack("<fII", mag, 0, duration)
            )
        groups["SPEL"].append(record("SPEL", local + 0x950 + i, 0, body))


def verify(rows, ids, local, fields, u):
    assert [0x950 + i for i, skill in enumerate(SPELLS) if skill[4]] == list(SKILLS)
    assert u(ids[0x935][2]["DATA"], 32) == 0x435A3
    npc = next(a for t, j, _, a in rows if j == local + 0x805)
    assert [u(v) - local for k, v in fields(npc) if k == "SPLO"] == list(SKILLS)
    assert u(ids[0x805][2]["SPCT"]) == len(SKILLS)
    for effect, av in ((0x946, 24), (0x947, 26), (0x948, 24)):
        data = ids[effect][2]["DATA"]
        assert u(data) == 0x8805 and u(data, 16) == 43
        assert u(data, 64) == 0 and u(data, 68) == av
    for spell, effect, rate in ((0x953, 0x946, 35), (0x963, 0x947, 50), (0x970, 0x948, 7)):
        assert u(ids[spell][2]["EFID"]) == local + effect
        assert st.unpack("<fII", ids[spell][2]["EFIT"]) == (rate, 0, 1)
    for effect in (0x943, 0x944):
        assert u(ids[effect][2]["DATA"], 16) == 0xFFFFFFFF
    for i, (_, title, _, effects, desc) in enumerate(SPELLS):
        data = next(a for t, j, _, a in rows if j == local + 0x950 + i and t == "SPEL")
        attrs = dict(fields(data))
        skill = 0x950 + i in SKILLS
        assert u(attrs["SPIT"], 20) == (0 if 0x950 + i in SELF else 3)
        if skill:
            assert desc and attrs["DESC"] == desc.encode() + bytes(1)
            assert attrs["FULL"] == title.encode() + bytes(1)
            assert all(EFFECTS[e][3] == 1 for e, _, _ in effects)
        assert [u(v) - local - 0x930 for k, v in fields(data) if k == "EFID"] == [
            e for e, _, _ in effects
        ]
        assert [st.unpack("<fII", v) for k, v in fields(data) if k == "EFIT"] == [
            (m, 0, d) for _, m, d in effects
        ]
    for i in range(len(EFFECTS)):
        data = ids[0x930 + i][2]["DATA"]
        assert (
            len(data) == 152
            and not any(data[72:80])
            and u(data, 84) == (0 if EFFECTS[i][3] in (1, 41) else 3)
        )
