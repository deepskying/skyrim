"""Generate a portable, offline inspection page from the game meshes and final WAVs."""
from base64 import b64encode
from pathlib import Path
import json
import struct
import zipfile
from bs_plugin import OUTPUT, ROOT, routes, stem
from bs_voice import LINES, SERANA
from probe_mesh import COLORS, models

page = Path(__file__).with_name("probe_view.html").read_text("utf8")
groups = {}
for name, mesh in models():
    data = []
    for mat, faces in mesh.parts.items():
        points = [round(x*1000) for face in faces for v in face for x in v]
        data.append([COLORS[mat],b64encode(struct.pack(f"<{len(points)}h",*points)).decode()])
    groups[name] = data

clips = {}
with zipfile.ZipFile(OUTPUT) as z:
    for slot, (_, ids) in routes().items():
        for pos, n in enumerate(ids, 1):
            if n in (229,18,19,25,231,232,233,55,213,214,123,124) and n not in clips:
                clips[n]=["瑟拉娜" if n in SERANA else "冰霜", *LINES[n],
                          b64encode(z.read(stem(slot,pos)+".wav")).decode()]
assert len(clips)==12
output = ROOT / "build/Ice-Probe.html"
output.write_text(page.replace("__MESH__",json.dumps(groups)).replace("__CLIPS__",json.dumps(clips)), "utf8")
print(output)
