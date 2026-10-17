#pragma once
// Pure rules for the queued magic arrow crafting order. No game types here so the
// limits, merging, progress, refund arithmetic and HUD labels stay offline testable.
#include "crafting_plan.h"
#include <cstdio>
#include <string>
#include <vector>
namespace craft_order_rules {
inline constexpr int perSpellLimit=10000;          // queued arrows of one spell
inline constexpr int materialLimit=28;             // locked stacks kept for the refund
struct Entry {
    // One entry per submitted batch, shared by arrows and bottles in FIFO order.
    int kind=0; // 0: magic arrow, 1: magic bottle
    std::uint32_t spell=0,arrow=0;
    int family=11;                                  // arrow family index, drives the diamond colour
    int total=0,remaining=0;                        // accepted and still to craft
    int manaPerArrow=0,chargePerArrow=0,goldPerArrow=0;
    std::vector<crafting::Stack> bases,materials;   // locked at order time, used for the refund
};
inline int Find(const std::vector<Entry>& entries,std::uint32_t spell) {
    for (std::size_t i=0;i<entries.size();++i) if (entries[i].spell==spell) return static_cast<int>(i);
    return -1;
}
inline int Queued(const std::vector<Entry>& entries,std::uint32_t spell,int kind=0) {
    int count=0;for(const auto& e:entries)if(e.spell==spell&&e.kind==kind)count+=e.remaining;return count;
}
inline bool Accept(const std::vector<Entry>& entries,std::uint32_t spell,int count,int kind=0) {
    return count>0&&count<=perSpellLimit&&Queued(entries,spell,kind)<=perSpellLimit-count&&entries.size()<4096;
}
// Never move a later batch ahead of an intervening order, even for the same spell.
inline void Add(std::vector<Entry>& entries,Entry batch) { entries.push_back(std::move(batch)); }
inline bool CanProduce(const std::vector<Entry>& entries,float mana){
    return !entries.empty()&&std::isfinite(mana)&&mana>=entries.front().manaPerArrow;
}
// One arrow per tick. Returns false once the entry is finished.
inline bool Advance(Entry& entry) {
    if (entry.remaining<=0) return false;
    --entry.remaining;
    return entry.remaining>0;
}
// Square brackets [0,1] of the arrows still to craft, for the diamond border.
inline double Progress(const Entry& entry) {
    return entry.total>0?static_cast<double>(entry.remaining)/entry.total:0.0;
}
// Bases are consumed in selection order, so the refund returns the tail of each stack.
inline std::vector<crafting::Stack> RefundBases(const Entry& entry) {
    int consumed=entry.total-entry.remaining;
    std::vector<crafting::Stack> refund;
    for(const auto& stack:entry.bases){
        const int used=std::min(stack.count,consumed);consumed-=used;
        if(stack.count>used)refund.push_back({stack.id,stack.count-used,0});
    }
    return refund;
}
// Charge is spent per arrow from the front of the locked basket. Whole items are spent,
// exactly like the crafting plan, so a partly used stack still returns its unused items.
inline std::vector<crafting::Stack> RefundMaterials(const Entry& entry) {
    if(entry.kind==1){
        std::vector<crafting::Stack> refund;
        for(auto s:entry.materials){const int count=entry.total>0?static_cast<int>(std::int64_t(s.count)*entry.remaining/entry.total):0;
            if(count>0)refund.push_back({s.id,count,s.units});}
        return refund;
    }
    std::int64_t left=static_cast<std::int64_t>(entry.total-entry.remaining)*entry.chargePerArrow;
    std::vector<crafting::Stack> refund;
    for (const auto& stack:entry.materials) {
        if (stack.count<=0) continue;
        if (left<=0) { refund.push_back({stack.id,stack.count,stack.units}); continue; }
        const std::int64_t capacity=static_cast<std::int64_t>(stack.count)*stack.units;
        if (left>=capacity) { left-=capacity; continue; }
        const int used=static_cast<int>((left+stack.units-1)/stack.units);
        const int returned=stack.count-used;
        if (returned>0) refund.push_back({stack.id,returned,stack.units});
        left=0;
    }
    return refund;
}
inline int RefundGold(const Entry& entry) { return entry.remaining*entry.goldPerArrow; }
// HUD label: exact below 1000, one decimal K above it, whole thousands without the decimal.
inline std::string CountLabel(int count) {
    if (count<0) count=0;
    if (count<1000) return std::to_string(count);
    const double thousands=count/1000.0;
    const int whole=static_cast<int>(thousands);
    char buffer[16]{};
    if (std::abs(thousands-whole)<0.05) std::snprintf(buffer,sizeof(buffer),"%dK",whole);
    else std::snprintf(buffer,sizeof(buffer),"%.1fK",thousands);
    return buffer;
}
// Pause reasons in priority order; an empty result means the queue may advance.
enum class Pause { none, panel, loading, dead, combat };
inline const char* Reason(Pause pause) {
    switch (pause) {
    case Pause::panel: return "工坊打开中";
    case Pause::loading: return "载入中";
    case Pause::dead: return "等待复活";
    case Pause::combat: return "战斗中暂停";
    default: return "";
    }
}
inline Pause Evaluate(bool panelOpen,bool loading,bool dead,bool combat,bool pauseInCombat) {
    if (loading) return Pause::loading;
    if (dead) return Pause::dead;
    if (panelOpen) return Pause::panel;
    if (combat&&pauseInCombat) return Pause::combat;
    return Pause::none;
}
// Co-save encoding. One record holds every queued spell; the loader supplies the form ID
// resolver so this stays independent of the game.
inline constexpr std::uint32_t recordVersion=2;
inline constexpr int baseKindMax=32,materialKindMax=128;
inline void Push(std::vector<std::uint32_t>& words,const crafting::Stack& stack) {
    words.push_back(stack.id);words.push_back(static_cast<std::uint32_t>(stack.count));words.push_back(static_cast<std::uint32_t>(stack.units));
}
inline bool Read(const std::vector<std::uint32_t>& words,std::size_t& at,crafting::Stack& stack) {
    if (at+3>words.size()) return false;
    stack={words[at],static_cast<int>(words[at+1]),static_cast<int>(words[at+2])};at+=3;return true;
}
inline std::vector<std::uint32_t> Encode(const std::vector<Entry>& entries) {
    std::vector<std::uint32_t> words{recordVersion,static_cast<std::uint32_t>(entries.size())};
    for (const auto& entry:entries) {
        words.push_back(static_cast<std::uint32_t>(entry.kind));
        words.push_back(entry.spell);words.push_back(entry.arrow);words.push_back(static_cast<std::uint32_t>(entry.family));
        words.push_back(static_cast<std::uint32_t>(entry.total));words.push_back(static_cast<std::uint32_t>(entry.remaining));
        words.push_back(static_cast<std::uint32_t>(entry.manaPerArrow));words.push_back(static_cast<std::uint32_t>(entry.chargePerArrow));
        words.push_back(static_cast<std::uint32_t>(entry.goldPerArrow));
        words.push_back(static_cast<std::uint32_t>(entry.bases.size()));
        for (const auto& stack:entry.bases) Push(words,stack);
        words.push_back(static_cast<std::uint32_t>(entry.materials.size()));
        for (const auto& stack:entry.materials) Push(words,stack);
    }
    return words;
}
// Resolve maps a saved ID onto this load order; a spell or arrow that no longer resolves
// drops its entry so the caller can refund the locked resources.
template <class Resolve>
bool Decode(const std::vector<std::uint32_t>& words,std::vector<Entry>& out,Resolve resolve) {
    out.clear();
    if (words.size()<2||(words[0]!=1&&words[0]!=recordVersion)) return false;
    const std::uint32_t count=words[1];
    if (count>static_cast<std::uint32_t>(baseKindMax*materialKindMax)) return false;
    std::size_t at=2;
    for (std::uint32_t i=0;i<count;++i) {
        Entry entry;
        if(words[0]>=2){if(at>=words.size()||words[at]>1)return false;entry.kind=static_cast<int>(words[at++]);}
        if (at+9>words.size()) return false;
        entry.spell=words[at];entry.arrow=words[at+1];entry.family=static_cast<int>(words[at+2]);
        entry.total=static_cast<int>(words[at+3]);entry.remaining=static_cast<int>(words[at+4]);
        entry.manaPerArrow=static_cast<int>(words[at+5]);entry.chargePerArrow=static_cast<int>(words[at+6]);
        entry.goldPerArrow=static_cast<int>(words[at+7]);
        const std::uint32_t bases=words[at+8];at+=9;
        if (bases>static_cast<std::uint32_t>(baseKindMax)) return false;
        for (std::uint32_t b=0;b<bases;++b) { crafting::Stack stack; if (!Read(words,at,stack)) return false; entry.bases.push_back(stack); }
        if (at>=words.size()) return false;
        const std::uint32_t materials=words[at++];
        if (materials>static_cast<std::uint32_t>(materialKindMax)) return false;
        for (std::uint32_t m=0;m<materials;++m) { crafting::Stack stack; if (!Read(words,at,stack)) return false; entry.materials.push_back(stack); }
        // Reject records that cannot describe a queued batch instead of trusting them.
        if (entry.family<0||entry.family>=12||entry.total<=0||entry.remaining<0||entry.remaining>entry.total||entry.remaining>perSpellLimit||
            entry.manaPerArrow<0||entry.chargePerArrow<0||entry.goldPerArrow<0) return false;
        std::uint32_t spell=0,arrow=0;
        resolve(entry.spell,spell);resolve(entry.arrow,arrow);
        entry.spell=spell;entry.arrow=arrow;
        auto remap=[&](std::vector<crafting::Stack>& stacks,bool materials){
            std::vector<crafting::Stack> kept;
            for(auto s:stacks){std::uint32_t id=0;if(s.count<=0||s.units<0||(materials&&s.units==0))return false;
                resolve(s.id,id);s.id=id;kept.push_back(s);}
            stacks=std::move(kept);return true;
        };
        if(!remap(entry.bases,false)||!remap(entry.materials,true))return false;
        if(entry.remaining==0)continue;
        out.push_back(std::move(entry));
    }
    return at==words.size();
}
}
