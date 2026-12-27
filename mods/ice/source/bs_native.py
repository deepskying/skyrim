"""Build the prologue edition without altering the parallel combat development tree."""

from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
native = root / "native"
out = root / "build/BS00"
out.mkdir(exist_ok=True, parents=True)
cpp = (native / "src/main.cpp").read_text("utf8")


def change(old, new):
    global cpp
    assert cpp.count(old) == 1, old
    cpp = cpp.replace(old, new)


change("BingShuang.esp","Ice.esp")
change("BingShuang.log","Ice.log")
change('#include "rules.h"', '#include "rules.h"\n#include <cstdint>\n#include "../../companion-core/native/client.h"')
change(
    "void update(RE::PlayerCharacter",
    '#include "bs_runtime.inl"\nvoid update(RE::PlayerCharacter',
)
change("now += dt;", "now += dt;\n    bs00::tick(player, dt);")
change("ready = true;", "bs00::init(data);\n        ready = true;")
change(
    "return SKSE::GetMessagingInterface()",
    "bs00::saveHooks();\n    return SKSE::GetMessagingInterface()",
)
change("version 2.0.3", "version 3.0.0")
change(
    "auto *skill = spells[id];",
    "auto *skill = spells[id];\n            if (id >= Drain) { if(c->HasSpell(skill)) c->RemoveSpell(skill); continue; }",
)
change(
    "auto &v = s.blood;",
    "if (e->spell == spells[Awaken] || e->spell == spells[Circle] || e->spell == spells[Mist] || e->spell == spells[Escape]) continue;\n                auto &v = s.blood;",
)
change("&& rescue(c)", "&& false")
change("bloodScan(c);", "// Blood magic stays locked until the final chapter.")
change("state.blood.power.gain(now, 18);", "")
(out / "main.cpp").write_text(cpp, "utf8")
subprocess.run(
    ["xmake", "build", "-y", "-F", "bs00.lua", "BS00Native"], cwd=native, check=True
)
