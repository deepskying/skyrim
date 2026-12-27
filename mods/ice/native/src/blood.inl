// Included inside the plugin namespace after the shared targeting and scene helpers.
float maxHealth(A *a) {
    return std::max(1.f, av(a, AV::kHealth) -
                             a->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kDamage, AV::kHealth));
}
float healthRatio(A *a) { return sat(av(a, AV::kHealth) / maxHealth(a)); }

bool rescue(A *c) {
    auto &v = state.blood;
    if (now < v.rebirth || (!c->AsActorState()->IsBleedingOut() && healthRatio(c) > .1f))
        return false;
    if (!cast(c, c, Rebirth) || !cast(c, c, Mist))
        return false;
    v.rebirth = now + 180;
    v.mist = now + 3;
    state.cancel();
    c->AsActorValueOwner()->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, AV::kHealth,
                                              maxHealth(c) * .4f);
    return true;
}

bool bloodTarget(A *c, A *t) {
    return enemy(c, t) && av(t, AV::kResistMagic) < 100 &&
           (t->GetPosition() - c->GetPosition()).Length() <= range && clearPath(c, chest(c), chest(t));
}
// Split the damage between native absorb and damage effects. No scripted healing on a resisted cast.
bool bloodDamage(A *c, A *t, float amount, bool drain = false) {
    auto &v = state.blood;
    amount *=
        (v.power.active(now) ? 1.5f : 1.f) * ((v.fight.moon.left || now < v.fight.moon.next) ? 1.2f : 1.f);
    float ratio = leechRatio(healthRatio(c), drain);
    if (state.samples.size() < 32)
        state.samples.push_back({t->GetHandle(), BloodHit, av(t, AV::kHealth), av(t, AV::kStamina),
                                 av(t, AV::kResistFrost), av(t, AV::kResistMagic)});
    if (!cast(c, t, Leech, 0, amount * ratio))
        return false;
    if (ratio < 1 && alive(t))
        cast(c, t, BloodHit, 0, amount * (1 - ratio));
    return true;
}
void bloodBurst(A *c, V center) {
    auto &f = state.blood.fight;
    if (f.bursts.size() < 12)
        f.bursts.push_back({center, now});
    for (auto h : state.nearby) {
        auto ptr = h.get();
        auto *t = ptr.get();
        if (!alive(t) || (chest(t) - center).Length() > rainRadius ||
            ((chest(t) - center).Length() > 1 && !clearPath(c, center, chest(t))))
            continue;
        if (bloodTarget(c, t))
            bloodDamage(c, t, 120);
    }
}
bool bloodStrike(A *c, A *t, float damage, bool drain = false) {
    if (!bloodTarget(c, t))
        return false;
    auto &v = state.blood;
    auto id = t->GetFormID();
    V center = chest(t);
    bool shattered = breakIce(c, t, state.marks[id]);
    if (!bloodDamage(c, t, damage, drain))
        return false;
    auto &m = v.fight.marks[id];
    v.power.gain(now, (drain ? 10 : 5) + (m.remaining ? 3 : 0));
    bool full = m.add(now);
    if (full)
        c->AsActorValueOwner()->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, AV::kMagicka, 40);
    if (full || shattered)
        bloodBurst(c, center);
    spdlog::info("blood target={:08X} energy={} marks={} shattered={}", id, v.power.energy, m.count,
                 shattered);
    return true;
}
void boilBlood(A *c, V center) {
    state.blood.fight.bursts.push_back({center, now});
    for (auto h : state.nearby) {
        auto ptr = h.get();
        auto *t = ptr.get();
        if (!alive(t))
            continue;
        float d = (chest(t) - center).Length();
        if (d <= rainRadius && (d < 1 || clearPath(c, center, chest(t))))
            bloodStrike(c, t, 250.f * (2 - healthRatio(t)));
    }
}
void bloodScan(A *c) {
    auto &v = state.blood;
    auto &f = v.fight;
    const V pos = c->GetPosition();
    const float hp = healthRatio(c);
    Handle best{}, close{};
    float score = -100, nearest = 3 * meter;
    int count = 0, inside = 0;
    for (auto h : state.nearby) {
        auto ptr = h.get();
        auto *t = ptr.get();
        if (!bloodTarget(c, t))
            continue;
        float d = (t->GetPosition() - pos).Length();
        float rank = bloodRank(av(t, AV::kResistFrost), healthRatio(t), d);
        if (rank > score) {
            score = rank;
            best = h;
        }
        if (d < nearest) {
            close = h;
            nearest = d;
        }
        if (d <= radius)
            ++inside;
        ++count;
    }
    if (auto threat = close.get();
        threat && hp < .5f && now >= v.escape && cast(c, c, Bats) && cast(c, c, Escape)) {
        v.escape = now + 30;
        v.mist = now + 2;
        state.cancel();
        c->InitiateFlee(threat.get(), true, true, true, nullptr, nullptr, 3 * meter, 8 * meter);
        return;
    }
    auto focus = best.get();
    if (focus && v.power.energy == 100 && cast(c, c, Awaken)) {
        v.power.awaken(now);
        v.next = now;
    }
    if (focus && now >= v.next) {
        auto *t = focus.get();
        bool resistant = av(t, AV::kResistFrost) >= 75;
        bool finisher = healthRatio(t) < .35f;
        auto start = [&](Spell id, float &readyAt, float cooldown) {
            if (now < readyAt || !cast(c, c, id))
                return false;
            readyAt = now + cooldown;
            v.next = now + (resistant || v.power.active(now) ? .85f : 1.6f);
            return true;
        };
        if ((hp < .5f || resistant) && start(Drain, v.drain, 6)) {
            f.victim = best;
            f.drain = {3, now};
        } else if ((count >= 3 || v.power.active(now)) && start(Moon, v.moon, 120)) {
            f.moonPos = t->GetPosition();
            f.moon = {15, now};
        } else if (inside >= 2 && start(Circle, v.ring, 60)) {
            f.ring = {20, now};
        } else if (finisher && start(Boil, v.boil, 18)) {
            boilBlood(c, chest(t));
        } else if (start(Thorn, v.thorn, 12)) {
            V at = t->GetPosition();
            if (bloodStrike(c, t, 200)) {
                auto &mark = f.marks[t->GetFormID()];
                mark.remaining = 5;
                mark.bleedNext = now + 1;
                f.thorns.push_back({at, now});
            }
        } else if (start(Drain, v.drain, 6)) {
            f.victim = best;
            f.drain = {3, now};
        } else if (inside && start(Circle, v.ring, 60)) {
            f.ring = {20, now};
        } else if (start(Boil, v.boil, 18)) {
            boilBlood(c, chest(t));
        } else
            v.next = now + .25f;
    }
    if (f.drain.tick(now)) {
        auto victim = f.victim.get();
        if (!bloodStrike(c, victim.get(), 45, true))
            f.drain = {};
        else if (!f.drain.left && now < state.wings) {
            auto &rack = state.rack;
            int converted = std::min(2, rack.missing);
            for (int i = 0; i < converted; ++i)
                v.crimson[rack.queue[i]] = true;
            rack.replenish(now, 2);
            for (int i = 0; i < 6 && converted < 2; ++i) {
                int slot = (rack.cursor + i) % 6;
                if (rack.slots[slot].full && !v.crimson[slot]) {
                    v.crimson[slot] = true;
                    ++converted;
                }
            }
        }
    }
    bool ring = f.ring.tick(now), moon = f.moon.tick(now);
    if (ring || moon)
        for (auto h : state.nearby) {
            auto ptr = h.get();
            auto *t = ptr.get();
            if (!alive(t))
                continue;
            V foot = t->GetPosition();
            if (ring && (foot - pos).Length() <= radius)
                bloodStrike(c, t, 30, true);
            if (moon && alive(t) && (foot - f.moonPos).Length() <= 8 * meter &&
                clearPath(c, f.moonPos + V{0, 0, 70}, chest(t)))
                bloodStrike(c, t, 55);
        }
    std::erase_if(f.marks, [](auto &entry) { return now >= entry.second.until && !entry.second.remaining; });
    for (auto &[id, m] : f.marks) {
        if (!m.remaining || now < m.bleedNext)
            continue;
        --m.remaining;
        m.bleedNext += 1;
        auto *t = RE::TESForm::LookupByID<A>(id);
        bloodStrike(c, t, 20);
    }
}
void drawBlood(A *c, const Frame &frame) {
    auto &v = state.blood;
    auto &f = v.fight;
    V pos = c->GetPosition();
    if (now < v.mist) {
        for (int i = 0; i < 11; ++i) {
            float a = now * 5 + i * 2.4f;
            V offset = frame.right * (std::cos(a) * 52) + frame.front * (std::sin(a) * 52) +
                       frame.up * (i * 13.f + 10 * std::sin(a * 2));
            scene.draw(Bat, pos + offset, .85f, frame.front, std::sin(a * 3) * .6f);
        }
        for (int i = 0; i < 5; ++i)
            scene.draw(RedMist, pos + frame.up * (i * 30.f), .45f, frame.up, now * 2 + i);
        return;
    }
    if (v.power.active(now)) {
        const float left = v.power.awakening - now;
        const float age = 20.f - left;
        const float unfold = sat(age / .65f);
        const float k = sat(std::min(left, age) * 3.f);
        const float beat = age * 2.65f;
        V anchor = frame.basePos + frame.up * 11;
        if (auto *spine = c->Get3D()->GetObjectByName("NPC Spine2 [Spn2]"))
            anchor = spine->world.translate;
        anchor -= frame.front * 19;
        // direction() maps local +X to the actor's left, +Y up and +Z forward.
        // Rotate each wing around its own shoulder, keeping the crystal tips rigid.
        for (float side : {-1.f, 1.f}) {
            const V root = anchor + frame.right * (side * 5);
            const float sweep = .24f + .15f * std::sin(beat) + .83f * (1 - unfold);
            const float lift = .065f * std::cos(beat) - .42f * (1 - unfold);
            const V axis = frame.front * std::cos(sweep) + frame.right * (side * std::sin(sweep));
            const float roll = -side * lift;
            scene.draw(side < 0 ? BloodWing : BloodWingR, root, k, axis, roll);
            const auto basis = direction(axis, roll);
            constexpr std::array<V, 6> flecks{{{104, 97, -4}, {132, 66, -10}, {128, 22, -8},
                                              {99, -10, -9}, {60, -23, -8}, {30, 32, -12}}};
            for (size_t i = 0; i < flecks.size(); ++i) {
                const float phase = beat + i * 2.4f + side;
                V point = flecks[i];
                point.x *= -side;
                point.y += 3 * std::sin(phase);
                point.z += 2 * std::cos(phase);
                scene.draw(WingShard, root + basis * (point * k), k * (.63f + .22f * std::sin(phase)),
                           frame.up, phase);
            }
        }
        scene.draw(RedMist, pos + frame.up * 18, 1.2f * k, frame.up, now * .83f);
    }
    if (f.ring.left || now < f.ring.next) {
        scene.draw(RedMist, pos + frame.up * 12, radius / 100, frame.up, -now * .14f);
        if (now < state.ring)
            for (int i = 0; i < 16; ++i) {
                float a = i * 2.4f + now * .22f;
                scene.draw(RedCrystal,
                           pos + V{radius * .93f * std::cos(a), radius * .93f * std::sin(a),
                                   40 + 24 * std::sin(now * 3 + i)},
                           .19f, frame.up, a);
            }
    }
    if (f.moon.left || now < f.moon.next) {
        V orb = f.moonPos + frame.up * 390;
        scene.draw(Orb, orb, 1.75f, unit(chest(RE::PlayerCharacter::GetSingleton()) - orb), now * .07f);
        for (int i = 0; i < 18; ++i) {
            float a = i * 2.4f, r = 118 * std::sqrt(float(i));
            scene.draw(RedHail,
                       f.moonPos + V{r * std::cos(a), r * std::sin(a),
                                     360 * (1 - std::fmod(now * 1.6f + i * .37f, 1.f))},
                       1.2f);
        }
    }
    if (auto victim = f.victim.get(); alive(victim.get()) && (f.drain.left || now < f.drain.next)) {
        V from = chest(victim.get()), to = frame.basePos - frame.right * 24 + frame.front * 18;
        if (auto *hand = c->Get3D()->GetObjectByName("NPC L Hand [LHnd]"))
            to = hand->world.translate;
        V prev = from;
        for (int i = 1; i <= 20; ++i) {
            float u = i * .05f, a = u * 12 - now * 7;
            V point = mix(from, to, u) +
                      (frame.up * std::sin(a) + frame.right * std::cos(a)) * (22 * std::sin(3.14159f * u));
            V delta = point - prev;
            scene.draw(Thread, (point + prev) * .5f, delta.Length() * 1.15f, unit(delta));
            prev = point;
        }
    }
    std::erase_if(f.thorns, [](const Impact &i) {
        float age = now - i.born;
        if (age >= 1)
            return true;
        scene.draw(RedRidge, i.pos, sat(age * 6) * sat((1 - age) * 2));
        return false;
    });
    std::erase_if(f.bursts, [](const Impact &i) {
        float age = now - i.born;
        if (age > .45f)
            return true;
        scene.draw(RedBurst, i.pos, (1 + age * 12) * sat((.45f - age) * 6), {0, 0, 1}, age * 4);
        return false;
    });
}
