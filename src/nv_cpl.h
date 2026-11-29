#pragma once
#include "common.h"
#include "vsr_registry.h"
#include <cstdint>
namespace tiny {
class NvCpl {
    using Init = int(__cdecl*)(void*, void*, void*, void*);
    using Call = int(__cdecl*)(uintptr_t, void*, uintptr_t, void*);
    Call get_ = nullptr, set_ = nullptr;

  public:
    std::wstring path;
    bool expectedProduct = false;
    NvCpl();
    NvCpl(const NvCpl&) = delete;
    NvCpl& operator=(const NvCpl&) = delete;
    std::optional<DWORD> get(DWORD id) const;
    void set(DWORD id, DWORD value) const;
};
inline constexpr DWORD qualityId = 0x317, gpuId = 0x32F, flagsId = 0x330, indicatorBit = 0x100;
struct Live {
    DWORD quality, gpu, flags;
};
Live verify(const NvCpl&, const State&);
} // namespace tiny
