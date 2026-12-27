"""Check serialized paths, gates and English take coverage in the packaged ESP."""

import io
import journal
import reunion
from lips import validate
import wave
from zipfile import ZipFile
from build import NAME, ROOT, VERSION, fields, records, u, z
from dialogue import (
    fid,
    WAKE,
    WAKE_STEM,
    WAKE_OPTIONS,
    EXTRA,
    INFO,
    TOPIC,
    QUEST,
    GATE,
    BRANCH,
    SPECIAL,
    graph,
)


def check(archive):
    routes, voices = graph()
    data = archive.read(NAME + ".esp")
    rows = {j: (t, list(fields(b))) for t, j, _, b in records(data)}
    assert len(rows) == sum(1 for _ in records(data)), "Duplicate FormID"
    assert u(archive.read("SEQ/" + NAME + ".seq")) == QUEST
    assert archive.read("Scripts/SN01Voice.pex").startswith(bytes.fromhex("fa57c0de"))
    assert all(
        t in ("INFO", "DIAL")
        or (t == "QUST" and j in journal.TITLES)
        or (t, j) in {("NPC_", 0x02002B6C), ("ARMO", 0x0200E6A0)}
        for j, (t, _) in rows.items()
        if 0 < j < 0x03000000
    )
    assert all(0x800 <= j & 0xFFFFFF <= 0xFFF for j in rows if j >= 0x03000000)
    assert 0x02011973 not in rows
    assert {
        j - 0x02000000 for j, (t, _) in rows.items() if t == "INFO" and j < 0x03000000
    } == EXTRA.keys()
    journal.check(rows)
    reunion.check(archive, rows)
    wake = rows[fid(INFO, WAKE)][1]
    vanilla = rows[0x0200B668][1]
    assert [v for k, v in wake if k == "CTDA"][:-1] == [
        v for k, v in vanilla if k == "CTDA"
    ]
    assert u(dict(wake)["CTDA"], 12) == fid(GATE, WAKE)
    assert u(dict(wake)["ENAM"]) & 4
    for ident, extra in EXTRA.items():
        links = [u(v) for k, v in rows[0x02000000 + ident][1] if k == "TCLT"]
        assert all(fid(TOPIC, i) in links for i in extra)
        assert (30 in extra) == (422 in extra)
    assert dict(wake)["VMAD"] == dict(vanilla)["VMAD"]
    assert u(dict(vanilla)["PNAM"]) == fid(INFO, WAKE)
    assert [u(v) for k, v in wake if k == "TCLT"] == [
        fid(TOPIC, i) for i in WAKE_OPTIONS
    ]
    assert [u(v) for k, v in rows[0x0201195E][1] if k == "TCLT"] == [fid(TOPIC, 421)]
    assert dict(wake)["NAM1"] == z(voices["E01"][0])
    prefix = f"Sound/Voice/{NAME}.esp/DLC1SeranaVoice/" + WAKE_STEM
    with wave.open(io.BytesIO(archive.read(prefix + ".wav"))) as a:
        validate(archive.read(prefix + ".lip"), a.getnframes() / a.getframerate())
    expected = {prefix + ".wav"}
    for i, (key, title, replies, links) in routes.items():
        topic = dict(rows[fid(TOPIC, i)][1])
        info = rows[fid(INFO, i)][1]
        assert u(topic["QNAM"]) == QUEST
        assert u(dict(info)["ENAM"]) == (0x240 if links == ["@1194B"] else 0x200)
        if title:
            assert topic["FULL"] == z(title)
        assert [v for k, v in info if k == "NAM1"] == [z(voices[a][0]) for a in replies]
        assert [u(v) for k, v in info if k == "TCLT"] == [
            0x02000000 + int(a[1:], 16) if a.startswith("@") else fid(TOPIC, int(a))
            for a in links
        ]
        conditions = [(u(v, 8), u(v, 12)) for k, v in info if k == "CTDA"]
        assert (72, 0x02002B6C) in conditions
        if 484 <= i < 496 or 504 <= i < 510:
            assert conditions.count((58, reunion.PROPHECY)) == 2
            assert (58, journal.HOME) not in conditions
        if key.startswith("*") or i in SPECIAL:
            assert (74, fid(GATE, i)) in conditions and rows[fid(GATE, i)][0] == "GLOB"
        if key.startswith("*"):
            assert u(dict(rows[fid(BRANCH, i)][1])["SNAM"]) == fid(TOPIC, i)
        if i in (109, 110, 380, 478):
            assert (47, 0x02018EF3) in conditions
        for n in [v[12] for k, v in info if k == "TRDT"]:
            edid = topic["EDID"][:-1].decode().lower()
            name = f"Sound/Voice/{NAME}.esp/DLC1SeranaVoice/sn01_{edid}_{(fid(INFO,i))&0xffffff:08x}_{n}.wav"
            expected.add(name)
            with wave.open(io.BytesIO(archive.read(name))) as audio:
                validate(
                    archive.read(name[:-4] + ".lip"),
                    audio.getnframes() / audio.getframerate(),
                )
                assert audio.getnchannels() == 1 and audio.getframerate() == 44100
                assert (
                    len(audio.readframes(audio.getnframes()))
                    == audio.getnframes() * 2
                    > 0
                )
    assert expected == {a for a in archive.namelist() if a.endswith(".wav")}

    assert {n[:-4] + ".lip" for n in expected} == {
        n for n in archive.namelist() if n.endswith(".lip")
    }

    # Every optional opening must still lead to a stock question.
    def returns_to_stock(i):
        links = routes[i][3]
        return links and all(
            a.startswith("@") or returns_to_stock(int(a)) for a in links
        )

    assert all(
        returns_to_stock(i) for i in [*range(1, 55), 381, 382, 383, *range(417, 423), *range(516, 521)]
    )
    # No direct jump from an inquiry to the personal handover.
    parents = lambda i: {j for j, (_, _, _, edges) in routes.items() if str(i) in edges}
    assert parents(105) == {94, 95} and parents(523) == {469, 470}
    assert parents(106) == {94, 95, 469, 470}
    assert routes[523][3] == routes[105][3] == ["107", "108"]
    assert parents(110) == {109, 380}
    for i in (83, 99, 100, 104, 106, 110, 111, 112, 348, 372, 377, 378):
        assert not routes[i][3]
    print(
        f"Checked {len(routes)} topics, {len(expected)} WAV/LIP pairs, original exits and consent paths"
    )


if __name__ == "__main__":
    with ZipFile(ROOT / "build" / f"{NAME}-{VERSION}.zip") as src:
        check(src)
