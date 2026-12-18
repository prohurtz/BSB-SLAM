#include "../Driver/UniverseKeeper.h"
#include <cassert>
#include <iostream>

int main() {
    using universe_keeper::UniverseKeeper;
    using universe_keeper::kDefaultUniverseId;

    // 1. Pure SLAM boot (no base stations, no previous or configured universe):
    //    uses stable default universe ID and does not persist the fallback sentinel.
    {
        UniverseKeeper k;
        auto d1 = k.Update(0, 0);
        assert(d1.universeId == kDefaultUniverseId);
        assert(d1.shouldWriteHmd);
        assert(d1.shouldSyncTrackers);
        assert(!d1.shouldPersist);

        // Next frame after writing default to HMD: steady state, no redundant writes.
        auto d2 = k.Update(kDefaultUniverseId, 0);
        assert(d2.universeId == kDefaultUniverseId);
        assert(!d2.shouldWriteHmd);
        assert(!d2.shouldSyncTrackers);
        assert(!d2.shouldPersist);
        assert(!d2.adoptedExternalUniverse);
    }

    // 2. Lighthouse sees base stations, then HMD is placed on a desk (occlusion drops HMD universe to 0):
    //    latches Lighthouse universe, persists it, and restores it immediately on drop to 0.
    {
        UniverseKeeper k;
        constexpr uint64_t kLighthouseUniverse = 1704268974ULL;
        auto d1 = k.Update(kLighthouseUniverse, 0);
        assert(d1.universeId == kLighthouseUniverse);
        assert(!d1.shouldWriteHmd);
        assert(d1.shouldSyncTrackers);
        assert(d1.shouldPersist);
        assert(d1.adoptedExternalUniverse);

        // Steady frame while base stations remain visible.
        auto d2 = k.Update(kLighthouseUniverse, 0);
        assert(!d2.shouldWriteHmd);
        assert(!d2.shouldSyncTrackers);
        assert(!d2.shouldPersist);

        // HMD placed on desk -> driver_lighthouse drops CurrentUniverseId to 0.
        auto d3 = k.Update(0, kLighthouseUniverse);
        assert(d3.universeId == kLighthouseUniverse);
        assert(d3.shouldWriteHmd);
        assert(!d3.shouldSyncTrackers);
        assert(!d3.shouldPersist);

        // After restoring HMD universe to kLighthouseUniverse -> back to steady state.
        auto d4 = k.Update(kLighthouseUniverse, kLighthouseUniverse);
        assert(!d4.shouldWriteHmd);
        assert(!d4.shouldSyncTrackers);
        assert(!d4.shouldPersist);
    }

    // 3. Startup with base stations off, but Lighthouse reports PreviousUniverseId:
    //    adopts PreviousUniverseId so existing Room Setup is preserved automatically.
    {
        UniverseKeeper k;
        constexpr uint64_t kPrevUniverse = 1704268974ULL;
        auto d1 = k.Update(0, kPrevUniverse);
        assert(d1.universeId == kPrevUniverse);
        assert(d1.shouldWriteHmd);
        assert(d1.shouldSyncTrackers);
        assert(d1.shouldPersist);
        assert(d1.adoptedExternalUniverse);
    }

    // 4. Restart with base stations off and previously persisted universe_id in settings:
    //    restores persisted universe immediately without re-persisting.
    {
        constexpr uint64_t kSavedUniverse = 1704268974ULL;
        UniverseKeeper k(kSavedUniverse);
        auto d1 = k.Update(0, 0);
        assert(d1.universeId == kSavedUniverse);
        assert(d1.shouldWriteHmd);
        assert(d1.shouldSyncTrackers);
        assert(!d1.shouldPersist);
    }

    // 5. Boot with base stations off (default universe), then base stations turn on mid-session:
    //    smoothly adopts the real Lighthouse universe without fighting it.
    {
        UniverseKeeper k;
        auto d1 = k.Update(0, 0);
        assert(d1.universeId == kDefaultUniverseId);
        constexpr uint64_t kLighthouseUniverse = 1795684187ULL;
        auto d2 = k.Update(kLighthouseUniverse, 0);
        assert(d2.universeId == kLighthouseUniverse);
        assert(!d2.shouldWriteHmd);
        assert(d2.shouldSyncTrackers);
        assert(d2.shouldPersist);
        assert(d2.adoptedExternalUniverse);

        // Later occlusion drops HMD to 0 -> restores kLighthouseUniverse, not default.
        auto d3 = k.Update(0, kLighthouseUniverse);
        assert(d3.universeId == kLighthouseUniverse);
        assert(d3.shouldWriteHmd);
    }

    std::cout << "universe_keeper_tests passed\n";
    return 0;
}
