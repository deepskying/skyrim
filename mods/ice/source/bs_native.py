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
change('#include "rules.h"', '#include "rules.h"\n#include <cstdint>\n#include <random>\n#include "../../companion-core/native/client.h"')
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
change("version 2.0.3", "version 3.3.3")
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

# The placed field has its own visibility test. Preserve caster LOS for targeting.
change('#include "rules.h"', '#include "rules.h"\n#include "bs_damage.h"')
change("id != Erosion && id != Fatigue", "id != RainHit && id != Erosion && id != Fatigue")
change("if (!enemy(c, t))\n        return;\n    float frost",
       """if (!enemy(c, t, id != RainHit))
        return;
    auto *target = t->GetMagicTarget();
    if (!target || target->IsInvulnerable() || !target->CanAddActiveEffect()) {
        spdlog::info("protected {} target={:08X}", spells[id]->GetName(), t->GetFormID());
        return;
    }
    float frost""")
change("void specials(A *c,", '#include "bs_rain.inl"\nvoid specials(A *c,')
change("if (tick)\n        ++r.ticks;", """if (tick) {
        ++r.ticks;
        rainPulse(c, r);
    }""")
change("if (!tick && age >", "if (age >")
change("""        if (tick && (foot - r.origin).Length() <= rainRadius &&
            clearPath(c, r.origin + frame.up * 70, chest(t)))
            strike(c, t, RainHit);
""", "")

change("bool seen = false;", """bool seen = false;
        float lastClear{};
        std::array<float, SpellCount> inactiveSince{};""")
change("it->second.seen = true;", """it->second.seen = true;
    it->second.lastClear = now;
    bool damaging = false;""")
change("if ((id == RingBonus && !bonus) || (id == Chill && !slow)) {",
       """auto &since = it->second.inactiveSince[id];
        if ((id == RingBonus && !bonus) || (id == Chill && !slow)) {
            since = 0;""")
change("""        if (!effect && cast(c, t, id, 0, magnitude(id)))
            effect = ownedEffect(t, id);
        if (effect)
            effect->duration = ringDuration(effect->elapsedSeconds, state.ring - now);""",
       """        using namespace ice_damage;
        const auto action = maintain(effect, effect && effect->flags.any(RE::ActiveEffect::Flag::kInactive),
                                     now, since);
        if (action == Action::discard) {
            effect->Dispel(false);
            since = 0;
            spdlog::info("ring stale target={:08X} spell={}", t->GetFormID(), spells[id]->GetName());
            continue; // Retry on a later scan, never stack a replacement here.
        }
        if (action == Action::cast && cast(c, t, id, 0, magnitude(id)))
            effect = ownedEffect(t, id);
        if (effect && !effect->flags.any(RE::ActiveEffect::Flag::kInactive)) {
            effect->duration = ringDuration(effect->elapsedSeconds, state.ring - now);
            damaging |= id == Erosion;
        } else if (id == Erosion && (entered || now >= state.ringReport))
            spdlog::info("ring target={:08X} erosion={}", t->GetFormID(), effect ? "inactive" : "missing");""")
change("if (markDue && alive(t))", "if (markDue && damaging && alive(t))")
change("} else if (clearPath(c, chest(c), chest(t)) ||",
       """} else if (auto *mt = t->GetMagicTarget(); !mt || mt->IsInvulnerable() || !mt->CanAddActiveEffect()) {
                    if (now >= s.ringReport)
                        spdlog::info("ring protected target={:08X}", t->GetFormID());
                } else if (clearPath(c, chest(c), chest(t)) ||""")
change("else\n                    ++blocked;", """else {
                    ++blocked;
                    auto it = s.exposed.find(t->GetFormID());
                    if (it != s.exposed.end() && ice_damage::keepExposure(it->second.lastClear, now))
                        it->second.seen = true;
                }""")

# Sample only dispatched attacks, including the secondary shatter hit.
change("""    if (state.samples.size() < 32)
        state.samples.push_back({t->GetHandle(), id, av(t, AV::kHealth), av(t, AV::kStamina), frost, magic});
""", "")
change("    mc->CastSpellImmediate(", """    if ((id == LanceHit || id == RainHit || id == RidgeHit || id == Nova || id == Spike || id == Shatter)
        && state.samples.size() < 128)
        state.samples.push_back({t->GetHandle(), id, av(t, AV::kHealth), av(t, AV::kStamina),
                                 av(t, AV::kResistFrost), av(t, AV::kResistMagic)});
    mc->CastSpellImmediate(""")
change("auto rate = [t](Spell id) {", """if (damaging && state.samples.size() < 128)
            state.samples.push_back({t->GetHandle(), Erosion, av(t, AV::kHealth), av(t, AV::kStamina),
                                     av(t, AV::kResistFrost), av(t, AV::kResistMagic), now + .5f});
        auto rate = [t](Spell id) {""")

# Observe delayed HP changes without inferring attribution or dealing extra damage.
change("float hp, stamina, frost, magic;", "float hp, stamina, frost, magic;\n    float recheck{};")
change(cpp[cpp.index("void reportSamples()"):cpp.index("float magnitude(Spell")],
       """void reportSamples() {
    std::erase_if(state.samples, [](Sample &sample) {
        if (now < sample.recheck)
            return false;
        auto ptr = sample.actor.get();
        auto *t = ptr.get();
        if (!t || t->IsDeleted())
            return true;
        const float hp = av(t, AV::kHealth);
        spdlog::info("{} {} target={:08X} hp={:.1f}->{:.1f} stamina={:.1f}->{:.1f} frost={:.1f} magic={:.1f}",
                     sample.recheck ? "recheck" : "sample", spells[sample.spell]->GetName(),
                     t->GetFormID(), sample.hp, hp, sample.stamina, av(t, AV::kStamina), sample.frost, sample.magic);
        if (sample.recheck || hp < sample.hp || t->IsDead())
            return true;
        sample.recheck = now + .25f;
        return false;
    });
}
""")
(out / "main.cpp").write_text(cpp, "utf8")
subprocess.run(
    ["xmake", "build", "-y", "-F", "bs00.lua", "BS00Native"], cwd=native, check=True
)
