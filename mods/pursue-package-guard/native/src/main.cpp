#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <Windows.h>
#include <atomic>
#include "guard_code.h"

namespace
{
    SKSE::Trampoline trampoline{"PursuePackageGuard"};
    std::atomic_uint64_t hits{0};

    void Report(std::uintptr_t actor, std::uintptr_t caller) noexcept
    {
        const auto count = ++hits;
        if (count > 16 && (count & (count - 1)) != 0) return;
        const auto rva = caller - reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        // Only the captured caller has a verified actor context. Avoid calling
        // methods on game objects or retaining pointers across worker threads.
        std::uint32_t id = 0;
        const bool pursue = rva == package_guard::kPursueReturn;
        const bool known = pursue && actor && ReadProcessMemory(GetCurrentProcess(),
            reinterpret_cast<const void*>(actor + 0x14), &id, sizeof(id), nullptr);
        try {
            SKSE::log::warn("Null package dispatch skipped count={} callerRVA=0x{:X} procedure={} actorRefID={}",
                count, rva, pursue ? "Pursue slot 2" : "unknown",
                known ? std::format("{:08X}", id) : "unknown");
        } catch (...) {
            // Diagnostics must never unwind through the generated code.
        }
    }
}

extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface* skse)
{
    auto path = SKSE::log::log_directory();
    if (!path) return false;
    *path /= "PursuePackageGuard.log";
    auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
    spdlog::set_default_logger(std::make_shared<spdlog::logger>("PursuePackageGuard", sink));
    spdlog::flush_on(spdlog::level::info);
    if (skse->RuntimeVersion() != REL::Version{1, 5, 97, 0}) {
        SKSE::log::error("Unsupported runtime, no patch written");
        return false;
    }
    SKSE::Init(skse);
    const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    const auto site = base + package_guard::kSite;
    const auto& tail = package_guard::kTail;
    if (std::memcmp(reinterpret_cast<const void*>(site - 16), tail.data(), tail.size()) != 0) {
        SKSE::log::error("Unexpected instructions near 0x3FA709, no patch written");
        return false;
    }
    trampoline.create(128);
    const auto code = package_guard::MakeGuard(site, reinterpret_cast<std::uintptr_t>(&Report));
    auto stub = trampoline.allocate(code.size());
    std::memcpy(stub, code.data(), code.size());
    FlushInstructionCache(GetCurrentProcess(), stub, code.size());
    trampoline.write_branch<5>(site, reinterpret_cast<std::uintptr_t>(stub));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    SKSE::log::info("PursuePackageGuard 0.1.0 installed at RVA 0x3FA709");
    return true;
}
