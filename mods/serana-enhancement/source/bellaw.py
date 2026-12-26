"""Check the private skin copy against the working YunDao SMP mesh."""

import xml.etree.ElementTree as ET

MODEL = r"yundao_hdt\hair\bellaw.nif"
XML = r"yundao_hdt\hair\bella.xml"


def check(model, xml, private, read, nif):
    # No FaceGen conversion: retain the entire original rig, skin partitions,
    # shader settings, collision surfaces and physics constraints.
    assert xml == read("meshes\\" + XML)
    assert ET.fromstring(xml).tag == "system"
    original = read("meshes\\" + MODEL)
    refs = {}

    def relocate(value):
        path = value.lower()
        if path.endswith((b".dds", b".xml")):
            root, name = path.split(b"\\", 1)
            target = root + b"\\" + private.encode() + name
            refs[name] = target
            return target
        return value

    assert nif(original, relocate) == model
    assert set(refs) == {
        XML.encode(),
        rb"yundao_hdt\hair\bella.dds",
        rb"yundao_hdt\hair\bella_n.dds",
    }
    for marker in (
        b"HDT Skinned Mesh Physics Object",
        b"newsea sims2 hair yu1",
        b"newsea sims2 hair yu2",
        b"dd1 8",
        *refs.values(),
    ):
        assert marker in model
