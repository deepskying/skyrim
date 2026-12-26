#include "guard_code.h"
#include <Windows.h>
#include <cstdio>

using Word = std::uintptr_t;
static Word reportedActor, reportedCaller, calls;

static void Report(Word actor, Word caller)
{
    reportedActor = actor;
    reportedCaller = caller;
}

static Word Dispatch(Word* self, Word* context)
{
    ++calls;
    return self[1] + context[0];
}

int main()
{
    // Recreate 27464's stack frame and cleared output, then execute its
    // actual tail with the same five-byte branch used by the plugin.
    constexpr auto prefix = std::to_array<std::uint8_t>({
        0x40,0x53,0x56,0x41,0x56,0x48,0x83,0xEC,0x40,
        0x48,0x8B,0xD9, 0x48,0x8B,0xF2, 0x49,0x8B,0xC8,
        0x48,0xC7,0x06,0,0,0,0
    });
    auto page = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!page) return 1;
    std::memcpy(page, prefix.data(), prefix.size());
    auto tail = page + prefix.size();
    std::memcpy(tail, package_guard::kTail.data(), package_guard::kTail.size());
    auto site = tail + 16;
    auto stub = page + 128;
    const auto guard = package_guard::MakeGuard(Word(site), Word(&Report));
    std::memcpy(stub, guard.data(), guard.size());
    site[0] = 0xE9;
    const auto offset = static_cast<std::int32_t>(stub - (site + 5));
    std::memcpy(site + 1, &offset, 4);
    DWORD old;
    if (!VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &old)) return 2;
    FlushInstructionCache(GetCurrentProcess(), page, 4096);
    const auto run = reinterpret_cast<Word(*)(Word*, Word*, Word)>(page);
    Word table[]{0, Word(&Dispatch)};
    Word object[]{Word(table), 12};
    Word output = 99;
    if (run(object, &output, 30) != Word(object) || output != 42 || calls != 1 || reportedCaller) return 3;
    object[0] = 0;
    if (run(object, &output, 0x19E0F) || output || calls != 1 || reportedActor != 0x19E0F || !reportedCaller) return 4;
    object[0] = Word(table);
    if (run(object, &output, 1) != Word(object) || output != 13 || calls != 2) return 5;
    VirtualFree(page, 0, MEM_RELEASE);
    std::puts("PASS: original dispatch, null fallback with diagnostics, dispatch after fallback");
}
