"""Validate Skyrim scene audio from the emitted ESP, independently of the writer."""

from build import fields, records, u


def check_scene_audio(bundle, plugin, voices):
    names = set(bundle.namelist())
    owner = {}
    quests = {}
    topics = {}
    infos = {}
    for kind, key, _, raw in records(bundle.read(plugin)):
        if kind not in {"SCEN", "QUST", "DIAL", "INFO"}:
            continue
        parts = list(fields(raw))
        row = dict(parts)
        if kind == "SCEN":
            quest = u(row["PNAM"])
            for tag, value in parts:
                if tag == "DATA":
                    topic = u(value)
                    assert owner.setdefault(topic, quest) == quest
        elif kind == "QUST":
            quests[key] = row["EDID"].rstrip(b"\0").decode("ascii")
        elif kind == "DIAL":
            topics[key] = row
        elif "TPIC" in row:
            infos.setdefault(u(row["TPIC"]), []).append(
                (key, sum(k == "TRDT" for k, v in parts))
            )
    assert set(owner) == set(voices)
    pairs = 0
    for topic, quest in owner.items():
        dial = topics[topic]
        assert (
            u(dial["QNAM"]) == quest and dial["SNAM"] == b"SCEN" and "EDID" not in dial
        ), hex(topic)
        prefix = quests[quest].lower()
        assert 0 < len(prefix) <= 10 and len(infos[topic]) == 1
        info, count = infos[topic][0]
        assert count > 0
        for pos in range(1, count + 1):
            stem = f"Sound/Voice/{plugin}/{voices[topic]}/{prefix}__{info & 0xFFFFFF:08x}_{pos}"
            for ext in (".wav", ".lip"):
                path = stem + ext
                assert path in names and bundle.getinfo(path).file_size > 20, path
            pairs += 1
    print(plugin, len(owner), "scene topics,", pairs, "voice pairs verified")
