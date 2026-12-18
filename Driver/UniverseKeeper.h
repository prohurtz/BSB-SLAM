#pragma once

#include <cstdint>

namespace universe_keeper {

// Stable fallback universe ID ("BSBS" in ASCII = 0x42534253 = 1112752723) used when
// neither Lighthouse nor saved settings have supplied a non-zero universe ID yet.
static constexpr uint64_t kDefaultUniverseId = 0x42534253ULL;

struct Decision {
    uint64_t universeId{0};
    bool shouldWriteHmd{false};
    bool shouldSyncTrackers{false};
    bool shouldPersist{false};
    bool adoptedExternalUniverse{false};
};

// Keeps SteamVR's Chaperone/Room Setup universe ID valid (non-zero) while BSB-SLAM
// overrides /user/head.
//
// When driver_lighthouse owns the Beyond HMD, setting the headset down on a desk (or
// running with base stations powered off) causes driver_lighthouse to reset the HMD's
// Prop_CurrentUniverseId_Uint64 to 0 after ~2 s of optical occlusion, which makes
// SteamVR drop to NotReady and pop Room Setup (C200).
//
// Policy:
// - If the HMD reports a non-zero universe (e.g. Lighthouse sees a base station), adopt
//   and persist it so we never fight Lighthouse or split Lighthouse controllers into a
//   different universe.
// - If the HMD drops to 0, immediately restore the latched, previous, configured, or
//   default non-zero universe ID.
class UniverseKeeper {
public:
    explicit UniverseKeeper(uint64_t configuredUniverseId = 0)
        : m_configuredUniverseId(configuredUniverseId),
          m_latchedUniverseId(configuredUniverseId) {}

    void SetConfigured(uint64_t configuredUniverseId) {
        m_configuredUniverseId = configuredUniverseId;
        if (m_latchedUniverseId == 0 && configuredUniverseId != 0) {
            m_latchedUniverseId = configuredUniverseId;
        }
    }

    uint64_t ActiveUniverseId() const {
        return m_latchedUniverseId != 0 ? m_latchedUniverseId : kDefaultUniverseId;
    }

    Decision Update(uint64_t hmdCurrentUniverse, uint64_t hmdPreviousUniverse) {
        Decision d;
        if (hmdCurrentUniverse != 0) {
            const bool externalChanged = (hmdCurrentUniverse != m_latchedUniverseId);
            const bool needSync = externalChanged || (hmdCurrentUniverse != m_lastSyncedTrackerUniverse);
            const bool shouldPersist =
                (hmdCurrentUniverse != kDefaultUniverseId) &&
                (hmdCurrentUniverse != m_configuredUniverseId);
            m_latchedUniverseId = hmdCurrentUniverse;
            if (shouldPersist) {
                m_configuredUniverseId = hmdCurrentUniverse;
            }
            if (needSync) {
                m_lastSyncedTrackerUniverse = hmdCurrentUniverse;
            }
            d.universeId = hmdCurrentUniverse;
            d.shouldWriteHmd = false;
            d.shouldSyncTrackers = needSync;
            d.shouldPersist = shouldPersist;
            d.adoptedExternalUniverse = externalChanged;
            return d;
        }

        // HMD universe dropped to 0 (base stations occluded or powered off).
        uint64_t target = m_latchedUniverseId;
        bool shouldPersist = false;
        bool adopted = false;
        if (target == 0 && hmdPreviousUniverse != 0) {
            target = hmdPreviousUniverse;
            m_latchedUniverseId = target;
            adopted = true;
            if (target != kDefaultUniverseId && target != m_configuredUniverseId) {
                m_configuredUniverseId = target;
                shouldPersist = true;
            }
        }
        if (target == 0) {
            target = kDefaultUniverseId;
            m_latchedUniverseId = target;
        }

        const bool needSync = (target != m_lastSyncedTrackerUniverse);
        if (needSync) {
            m_lastSyncedTrackerUniverse = target;
        }
        d.universeId = target;
        d.shouldWriteHmd = true;
        d.shouldSyncTrackers = needSync;
        d.shouldPersist = shouldPersist;
        d.adoptedExternalUniverse = adopted;
        return d;
    }

private:
    uint64_t m_configuredUniverseId{0};
    uint64_t m_latchedUniverseId{0};
    uint64_t m_lastSyncedTrackerUniverse{0};
};

} // namespace universe_keeper
