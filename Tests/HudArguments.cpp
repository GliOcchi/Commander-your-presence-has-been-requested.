#include "../Source/Hud.hpp"

#include <cassert>
#include <limits>
#include <unordered_set>

using namespace nda_sdk;

// Give the SDK the same allocator interface it uses in the game, with nonzero
// backing storage so assigning an unconstructed FString cannot pass by chance.
class PoisonAllocator final : public FMallocLike {
public:
    UBOOL Exec(const WCHAR*, void*) override { return false; }
    void* Malloc(DWORD bytes, DWORD alignment) override {
        auto* allocation = _aligned_malloc(bytes, alignment);
        assert(allocation);
        std::memset(allocation, 0xcd, bytes);
        assert(owned.insert(allocation).second);
        return allocation;
    }
    void* Realloc(void*, DWORD, DWORD) override { std::abort(); }
    void Free(void* allocation) override {
        if (owned.erase(allocation) != 1) std::exit(42);
        _aligned_free(allocation);
    }
    void Tick(FLOAT) override {}
    UBOOL IsThreadSafe() override { return false; }
    void GetAllocationInfo(SIZE_T*, SIZE_T*) override {}
    void GetPS3AllocationInfo(void*, void*, void*) override {}
    void CheckMemoryFragmentation(void*) override {}
    UBOOL TrimMemory(SIZE_T, UBOOL) override { return false; }
    UINT BioHeapCheck() override { return 0; }

    std::unordered_set<void*> owned;
};

int main() {
    using normandy::detail::hasReadableFont;
    assert(hasReadableFont(12.0f, 43.0f));
    assert(!hasReadableFont(24.0f, 24.0f));
    assert(!hasReadableFont(0.0f, 0.0f));
    assert(!hasReadableFont(12.0f, std::numeric_limits<float>::infinity()));
    PoisonAllocator allocator;
    FMallocLike* gameAllocator = &allocator;
    GMalloc = &gameAllocator;
    for (std::size_t row = 0; row < normandy::ToastStack::capacity; ++row) {
        const auto name = L"normandyAlertLabel_" + std::to_wstring(row);
        {
            const auto args = normandy::detail::duplicateLabelArguments(name, row);
            assert(args.Count() == 2);
            assert(args(0).Type == 3 && name == args(0).S.Chars());
            assert(args(1).Type == 2 && args(1).N == static_cast<float>(42000 + row));
            assert(args(1).S.Empty());
        }
        assert(allocator.owned.empty());
    }
}
