"""Verify the playable package and make a short local three-voice audition."""

from home_dialogue import INVITES, MENUS, blocks, options, actor as role_slot, cond, OWNER
import array
import io
import wave

from forms import fields, records, p
from bs_scene_audio import check_scene_audio
from mesh_patch import verify_meshes
from package import WORK, H, archive, collections, count, re, read, u, z, zipfile
from speech import lips


def verify():
    lines = read()
    source = (WORK / "BSHomeStory.psc").read_text("utf8")
    answers = {int(n) for n in re.findall(r"ask\((\d+)\)", source)}
    with zipfile.ZipFile(archive) as bundle:
        assert not bundle.testzip()
        verify_meshes(bundle)
        types = {"I": "BSIceVoice", "M": "FemaleOldKindly", "S": "DLC1SeranaVoice"}
        check_scene_audio(
            bundle,
            "BSHome.esp",
            {H + 0x1000 + int(key): types[row[0]] for key, row in lines.items()},
        )
        names = set(bundle.namelist())
        assert len(names) == len(bundle.namelist())
        assert not any(n.endswith(".esm") for n in names)
        data = bundle.read("BSHome.esp")
        all_records = list(records(data))
        byid = {j: (k, fl, list(fields(a))) for k, j, fl, a in all_records}
        assert len(byid) == len(all_records)
        assert count(data) - 1 == u(dict(byid[0][2])["HEDR"], 4)
        assert {i for i in byid if i < H} == {0, 60, 0xD74}

        def item(key, kind):
            k, _fl, fs = byid[H + key]
            assert k == kind, (key, k, kind)
            return dict(fs)

        for key in answers:
            item(0x1400 + key, "MESG")
        for key in re.findall(r"(?:ref\(|place\(\w+,)(0x[0-9A-Fa-f]+)", source):
            assert byid[H + int(key, 16)][1] & 1024
        # Old save choices must not disclose the secret or play the packing scene.
        retired = {*range(438, 454), *range(464, 468), 478, 487}
        assert retired.isdisjoint(map(int, lines))
        assert not ({54, 55} & answers)
        assert set(range(65, 70)) <= answers
        assert all(H + 0x1400 + n not in byid for n in (54, 55))
        morning = source.split("Function breakfast()")[1].split("EndFunction")[0]
        assert "promise==" not in morning and "heal()" not in morning
        assert "If closeToIce && closeToSerana" in morning
        assert "sharedHome=ask(69)==0" in morning
        private = source.split("Function privateTalk()")[1].split("EndFunction")[0]
        assert "bedChoice" not in private
        assert (
            "closeToIce = ask(67)==0" in private
            and "closeToSerana = ask(66)==0" in private
        )
        for marker, base in ((0x829, 0x82E), (0x82A, 0x82F)):
            assert byid[H + marker][1] & 2048
            assert u(item(marker, "REFR")["NAME"]) == H + base
            mesh = item(base, "STAT")["MODL"][:-1].decode().replace(chr(92), "/")
            assert "meshes/" + mesh in names
        for k in [0x80E, 0x80D]:
            assert u(item(k, "REFR")["XTEL"]) == H + (0x80D + 0x80E - k)
        for k in [0x800, 0x801, 0x80F]:
            item(k, "QUST")
        for quest, goals in ((0x800, {10, 20}), (0x801, {100, 110, 120, 130, 140, 142, 143, 144, 150})):
            parts = byid[H + quest][2]
            assert [v for k, v in parts if k == "ALST"] == [p(0)]
            assert item(quest, "QUST")["ANAM"] == p(1)
            targets = []
            for key, data in parts:
                if key == "QOBJ":
                    goal = int.from_bytes(data, "little")
                elif key == "QSTA":
                    assert data == bytes(8)
                    targets.append(goal)
            assert targets == sorted(goals)
        for marker in (0x830, 0x831, 0x832):
            assert item(marker, "REFR")["NAME"] == p(0x3B)
        assert "Event OnUpdate()\n    refreshGuide()" in source
        assert "guide(story,nextId)\n        story.SetObjectiveDisplayed(nextId)" in source
        assert b"BSHomeStory" in item(0x80F, "QUST")["VMAD"]
        assert b"BSHSignal" in item(0x822, "REFR")["VMAD"]
        assert len(bundle.read("SEQ/BSHome.seq")) == 12
        for script in ("BSHomeStory", "BSHSignal"):
            assert len(bundle.read("Scripts/" + script + ".pex")) > 300
        assert set(re.findall(r"@([0-9]+)", source)) == set()
        assert len([n for n in names if n.endswith(".wav")]) == len(lines) + 12
        expected = {k for k in lines}
        counts = collections.Counter()
        durations = collections.Counter()
        audio = {}
        for actor, key, dur in re.findall(r"speak\((\w+), (\d+), ([.0-9]+),", source):
            role, cn, _en = lines[key]
            assert actor == {"I": "ice", "M": "mother", "S": "serana"}[role]
            if key not in expected:
                continue
            expected.remove(key)
            n = int(key)
            inf = item(0x1200 + n, "INFO")
            assert inf["NAM1"] == z(cn)
            assert u(inf["TPIC"]) == H + 0x1000 + n
            assert item(0x1000 + n, "DIAL")["SNAM"] == b"SCEN"
            stem = f"bshtalk__{0x1200 + n:08x}_1"
            (name,) = [f for f in names if f.endswith("/" + stem + ".wav")]
            with wave.open(io.BytesIO(bundle.read(name))) as w:
                assert (
                    w.getframerate() == 44100
                    and w.getsampwidth() == 2
                    and w.getnchannels() == 1
                )
                seconds = w.getnframes() / 44100
                audio[key] = w.readframes(w.getnframes())
                assert abs(seconds + 0.46 - float(dur)) < 0.001
                assert max(map(abs, array.array("h", audio[key]))) > 650
            lips.validate(bundle.read(name[:-3] + "lip"), seconds)
            durations[role] += seconds
            counts[role] += 1
        assert not expected
        assert set(range(51, 101)) | set(range(135, 144)) <= set(map(int, lines))
        assert set(range(70, 81)) | {82} <= answers
        item(0xA00, "GLOB")
        for k in range(0xA01, 0xA09):
            mesh = item(k, "STAT")["MODL"][:-1].decode().replace(chr(92), "/")
            assert "meshes/" + mesh in names
        for i in range(6):
            for base, stat, off in (
                (0xA10, 0xA01, False),
                (0xA20, 0xA02, True),
                (0xA30, 0xA03, True),
                (0xA50, 0x80C, True),
                (0xA60, None, False),
            ):
                j = base + i
                rec = item(j, "REFR")
                assert byid[H + j][1] & 1024 and bool(byid[H + j][1] & 2048) == off
                assert u(rec["NAME"]) == (H + stat if stat else 0x3B)
        assert source.count("RemoveItem(gems,30)") == 1
        collect = source.split("Function collect()")[1].split("EndFunction")[0]
        assert (
            collect.index("ask(75)")
            < collect.index("GetItemCount(gems)<30")
            < collect.index("phase=14")
            < collect.index("RemoveItem")
        )
        assert (
            "If knows"
            in source.split("Function finishWard()")[1].split("EndFunction")[0]
        )
        assert "If perform()\n                    finishWard()" in source
        assert "resetRitual()\n                    phase=14" in source
        assert "return viewing() || cue.GetValue()==-1" in source
        assert "together=visitPlan!=1 && near(serana)" in source
        assert ".Say(" not in source and "Utility.Wait(duration)" not in source
        assert "While heard.GetValue()!=1" in source
        assert set(MENUS) <= answers
        assert 58 not in answers and 58 not in MENUS
        assert "question.SetValue(58)" not in source and "ice.Activate(player)" in source
        assert "speak(ice, 101," not in re.sub(r";/.*?/;", "", source, flags=re.S)
        for g in range(0x1505, 0x1508):
            assert item(g, "GLOB")["FLTV"] == p(0)
        for n, name, flag in INVITES:
            branch = item(n + 0x400, "DLBR")
            dial = item(n + 0x800, "DIAL")
            assert branch["DNAM"] == p(flag) and branch["SNAM"] == p(H + n + 0x800)
            assert branch["QNAM"] == dial["QNAM"] == p(H + 0x80F)
            assert dial["EDID"] == z(name) and dial["FULL"] == z("你接下来有什么打算？")
            assert item(n, "INFO")["TPIC"] == p(H + n + 0x800)
            assert [v for k,v in byid[H+n][2] if k=="NAM1"] == [z(lines[str(i)][1]) for i in (101,102,103)]
            gates = [cond(72, 0x03000805)[6:], cond(74, H + 0x1505)[6:]]
            if flag == 2:
                gates.append(cond(74, H + 0x1506)[6:])
            assert [v for k,v in byid[H+n][2] if k=="CTDA"] == gates
            for pos in range(1,4):
                for ext in ("wav", "lip"):
                    root = "Sound/Voice/BSHome.esp"
                    original = bundle.read(f"{root}/BSIceVoice/bshtalk__{0x1200+100+pos:08x}_1.{ext}")
                    for voice in ("BSIceVoice", "FemaleYoungEager"):
                        assert bundle.read(f"{root}/{voice}/bsh_{name.lower()}_{n:08x}_{pos}.{ext}") == original
        assert len(byid) == len(all_records)
        item(0x1502, "QUST")
        expected_entries = []
        segments = list(blocks())
        for ids in segments:
            assert len(set(ids)) == len(ids)
            for pos, n in enumerate(ids):
                cursor = len(expected_entries)
                tail = ids[pos:]
                expected_entries.append((n, cursor))
                item(0x1600 + n, "GLOB")
                assert item(0x2000 + cursor, "SCEN")["PNAM"] == p(OWNER)
                parts = byid[H + 0x2000 + cursor][2]

                def values(key):
                    return [u(v) for k, v in parts if k == key]

                assert values("DATA") == [H + 0x1000 + t for t in tail]
                assert values("SNAM") == values("ENAM") == list(range(len(tail)))
                actors = [role_slot(lines, t) for t in tail]
                assert values("ALID") == sorted(set(actors)) + actors
                for who, target in zip(actors, values("HTID"), strict=True):
                    assert target == 0xFFFFFFFF or (target != who and target in actors)
        calls = re.findall(r"speak\(\w+, (\d+), [.0-9]+, (\d+),", source)
        assert [(int(a), int(b)) for a, b in calls] == expected_entries
        assert len(segments) == source.count("    closeBlock()") - 1
        for q, idx, title, slot in options():
            off = q * 8 + idx
            assert item(0x3400 + off, "DLBR")["SNAM"] == p(H + 0x3800 + off)
            assert item(0x3800 + off, "DIAL")["FULL"] == z(title)
            assert item(0x3000 + off, "INFO")["TPIC"] == p(H + 0x3800 + off)
            assert [v for k, v in byid[H + 0x3000 + off][2] if k == "CTDA"] == [
                cond(74, H + 0x1500, q)[6:],
                cond(566, slot)[6:],
            ]
        print(
            len(segments),
            "blocks",
            len(expected_entries),
            "resumption points",
            len(MENUS),
            "menus",
            len(list(options())),
            "choices",
        )
        for n in range(141, 145):
            assert ("QOBJ", n.to_bytes(2, "little")) in byid[H + 0x801][2]
        print(
            len(names),
            "files",
            len(byid),
            "records",
            len(answers),
            "prompts",
            counts,
            dict(durations),
        )
        for name, keys in [
            ("WatchProposal", "64 65 66 67 68 69 70 71 72 73 74"),
            ("WatchRitual", "78 79 80 81 82 83 84 85 86 87 88 89 90 91"),
            ("WatchMother", "92 93 94 95 96 97 98 99 100 135 136"),
            ("WatchHome", "140 141 142 143"),
            ("TwoMages", "11 12 13 14 15 16 17 18"),
            ("Morning", "27 28 29 30 31 32 33 34 35"),
            ("WindowSeat", "37 38 39 40 41 42 43 44 45"),
            ("Reunion", "223 224 225 226 227"),
            ("Mother", "320 322 324 325"),
            ("Supper", "248 249 250 251 252 253 254 255"),
        ]:
            with wave.open(str(WORK / (name + ".wav")), "wb") as w:
                w.setparams((1, 2, 44100, 0, "NONE", "not compressed"))
                w.writeframes(bytes(26000).join(audio[k] for k in keys.split()))


if __name__ == "__main__":
    verify()
