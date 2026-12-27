#include <cassert>
#include <vector>
using ID = unsigned;
struct A {
    bool combat{};
    bool IsInCombat() { return combat; }
    bool IsDead() { return false; }
};
namespace spdlog {
template<class... Args> void info(Args...) {}
}
namespace RE {
enum class QUEST_OBJECTIVE_STATE { kDormant, kDisplayed };
struct Objective { int index{10}; QUEST_OBJECTIVE_STATE state{}; };
struct TESQuest {
    std::vector<Objective*> objectives;
    bool complete{};
    bool IsCompleted() { return complete; }
};
struct TESGlobal { float value{}; };
struct TESDataHandler {
    template<class T> T* LookupForm(ID, const char*) { return nullptr; }
    ID LookupFormID(ID id, const char*) { return id; }
};
struct PlayerCharacter {
    static A* GetSingleton() { static A player; return &player; }
};
}
#include "../home_invite.inl"

int main()
{
    A ice;
    RE::Objective goal;
    RE::TESQuest journal{{&goal}};
    RE::TESGlobal gate, greeting, done;
    invite = {&journal, &gate, &greeting, &done, 0x31d0, 0x31d1};
    auto tick = [] { invite.refresh(true, true, true); };
    for (auto topic : {invite.manual, invite.automatic}) {
        goal.state = RE::QUEST_OBJECTIVE_STATE::kDormant;
        done.value = 0;
        invite.onLoad();
        invite.refresh(false,true,true);
        assert(!gate.value);
        invite.refresh(true,false,true);
        assert(!gate.value);
        tick();
        assert(gate.value);
        greeting.value = 1;
        invite.topic(topic,false,&ice);
        assert(!greeting.value);
        invite.onLoad();
        invite.topic(topic,true,&ice);
        tick();
        assert(!done.value && gate.value);
        invite.topic(topic,false,&ice);
        ice.combat = true;
        invite.topic(topic,true,&ice);
        ice.combat = false;
        tick();
        assert(!done.value && gate.value);
        invite.topic(topic,false,&ice);
        invite.topic(topic,true,&ice);
        tick();
        assert(done.value && !gate.value);
        // An older save may already have objective 10 without the new completion flag.
        goal.state = RE::QUEST_OBJECTIVE_STATE::kDisplayed;
        done.value = 0;
        invite.onLoad();
        tick();
        assert(!gate.value);
    }
}
