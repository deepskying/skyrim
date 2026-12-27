"""Verify compiled quest, every resumable scene, voice ownership and files in the zip."""

import array
import io
import re
import wave
import zipfile
from collections import Counter

# isort: off
from pack import (
    ARCHIVE,
    BOOKS,
    CAST,
    GOALS,
    H,
    MENUS,
    NAME,
    ROOT,
    SCRIPT,
    blocks,
    picks,
    read,
)
from bs_scene_audio import check_scene_audio
from forms import fields, p, records, u, z
from speech import lips
from performance import AWAY, FACE, REACTIONS, SPEAKING

# isort: on


def verify():
    rows = read()
    voices = {"I": "BSIceVoice", "S": "DLC1SeranaVoice", "U": "MaleOrc"}
    lines = {H + 0x1000 + int(n): voices[r[0]] for n, r in rows.items()}
    with zipfile.ZipFile(ARCHIVE) as bundle:
        names = set(bundle.namelist())
        assert len(names) == len(bundle.namelist()) and not bundle.testzip()
        assert len(names) == len(rows) * 2 + 9
        assert bundle.read("SKSE/Plugins/BSCollege.dll")[:2] == b"MZ"
        assert bundle.read("SEQ/BSCollege.seq") == p(H + 0x80F)
        assert len(bundle.read("Scripts/BSCStory.pex")) > 6000
        check_scene_audio(bundle, NAME, lines)
        items = list(records(bundle.read(NAME)))
        by_id = {k - H: (t, list(fields(v))) for t, k, _, v in items if k}
        assert len(items) == len(by_id) + 1 and min(by_id) >= 0x800

        def item(n, expected):
            typ, values = by_id[n]
            assert typ == expected, (n, typ)
            return dict(values)

        assert b"BSCStory" in item(0x80F, "QUST")["VMAD"]
        assert item(0x1502, "QUST")["EDID"] == z("BSCTalk")
        assert {
            int.from_bytes(v, "little") for k, v in by_id[0x80F][1] if k == "QOBJ"
        } == set(GOALS)
        for n, book in enumerate(BOOKS):
            info = item(0x900 + n, "BOOK")
            assert info["FULL"] == z(book[0]) and info["DESC"] == z(
                "\n\n".join(book[1:])
            )
        for n in range(6):
            mesh = item(0x920 + n, "STAT")["MODL"][:-1].decode().replace(chr(92), "/")
            assert "meshes/" + mesh in names
        for q, _, _, *answers in MENUS:
            idx = 0x1400 + int(q)
            item(idx, "MESG")
            assert [v for k, v in by_id[idx][1] if k == "ITXT"] == list(map(z, answers))
        for q, i, title, slot in picks():
            addr = q * 8 + i
            assert item(0x3800 + addr, "DIAL")["FULL"] == z(title)
            assert u(item(0x3400 + addr, "DLBR")["SNAM"]) == H + 0x3800 + addr
            assert u(item(0x3000 + addr, "INFO")["CTDA"], 12) == slot
        item(0x1504, "GLOB")
        assert (SPEAKING.keys() | REACTIONS.keys() | AWAY) <= set(map(int, rows))
        assert SPEAKING[13] == (5, 16) and REACTIONS[142] == ("S", 6, 23)
        assert REACTIONS[244] == ("S", 5, 25)
        index = 0
        for ids in blocks():
            for pos in range(len(ids)):
                key = 0x2000 + index
                tail = ids[pos:]
                assert item(key, "SCEN")["PNAM"] == p(H + 0x1502)
                data = by_id[key][1]
                assert [u(v) for k, v in data if k == "DATA"] == [
                    H + 0x1000 + n for n in tail
                ]
                assert [u(v) for k, v in data if k == "ALID"][-len(tail) :] == [
                    CAST.index(rows[str(n)][0]) for n in tail
                ]
                assert [u(v) for k, v in data if k == "SNAM"] == list(range(len(tail)))
                emotions = [u(v) for k, v in data if k == "DEMO"]
                strengths = [u(v) for k, v in data if k == "DEVA"]
                assert list(zip(emotions, strengths, strict=True)) == [
                    SPEAKING.get(n, (0, 0)) for n in tail
                ]
                targets = [u(v) for k, v in data if k == "HTID"]
                for n, target in zip(tail, targets, strict=True):
                    if n in AWAY:
                        assert target == 0xFFFFFFFF
                index += 1
        assert index == sum(k == "SCEN" for k, _ in by_id.values())
        src = (ROOT / "BSCStory.psc").read_text("utf8")
        assert len(re.findall(r"speak\(\w+,\d+,", src)) == index
        assert "prophecy.SetStage" not in src and "prophecy.Stop" not in src
        assert (
            "journal.CompleteQuest()" in SCRIPT
            and "journal.SetStage(200)" not in SCRIPT
        )
        for n, (role, emotion, strength) in REACTIONS.items():
            actor = {"I": "ice", "S": "serana"}[role]
            assert role != rows[str(n)][0] and 0 < strength <= 100
            assert (
                f"ElseIf id=={n}\n        react({actor},{FACE[emotion]},{strength})"
                in src
            )
        assert "perform(speaking.GetValue() as Int)" in src
        print(len(SPEAKING), "expressive lines,", len(REACTIONS), "listener cues")
        totals = Counter()
        audio = {}
        for key, (who, cn, _) in rows.items():
            n = int(key)
            item(0x1600 + n, "GLOB")
            assert item(0x1200 + n, "INFO")["NAM1"] == z(cn)
            response = item(0x1200 + n, "INFO")["TRDT"]
            assert (u(response), u(response, 4)) == SPEAKING.get(n, (0, 0))
            assert response[20] == int(n in SPEAKING)
            path = f"Sound/Voice/{NAME}/{voices[who]}/bsctalk__{0x1200 + n:08x}_1"
            with wave.open(io.BytesIO(bundle.read(path + ".wav"))) as f:
                assert f.getparams()[:3] == (1, 2, 44100)
                duration = f.getnframes() / 44100
                audio[n] = f.readframes(f.getnframes())
            assert max(map(abs, array.array("h", audio[n]))) > 650, n
            lips.validate(bundle.read(path + ".lip"), duration)
            assert f",{n},{duration + 0.46:.3f}," in src
            totals[who] += duration
        print(
            len(names),
            "files",
            index,
            "scene entries",
            len(list(blocks())),
            "blocks",
            Counter(v[0] for v in rows.values()),
            round(sum(totals.values()), 1),
            "seconds",
        )
        for name, start, end in [
            ("Scholar", 20, 34),
            ("Soul", 85, 97),
            ("Flower", 139, 145),
            ("Book", 213, 227),
            ("Bridge", 234, 247),
        ]:
            with wave.open(str(ROOT / (name + ".wav")), "wb") as clip:
                clip.setparams((1, 2, 44100, 0, "NONE", ""))
                clip.writeframes(
                    bytes(30000).join(audio[n] for n in range(start, end + 1))
                )


if __name__ == "__main__":
    verify()
