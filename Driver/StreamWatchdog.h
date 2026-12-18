#pragma once

#include <cstdint>

namespace stream_watchdog {

enum class StallReason {
    None = 0,
    CallbackStalled,
    ImuCallbackStalled,
    NoInitialCallback,
    ConsecutivePoseFailures,
};

struct Config {
    // Trigger reconnect when IMU-rate SLAM callbacks stop arriving for this long.
    // Normal Mixed-mode callbacks arrive every ~1-5 ms even when cameras are covered.
    double callbackStallSeconds{2.5};

    // Trigger reconnect when the raw USB HID IMU callback stops arriving for this long.
    // Fires continuously even while the headset is motionless/face-down before SLAM locks.
    double imuStallSeconds{2.5};

    // If SLAM starts but never delivers a callback or valid pose within this window,
    // treat the session as wedged and reconnect.
    double initialStreamTimeoutSeconds{5.0};

    // Fallback for firmware that never emits callbacks: if polling getPose() stalls
    // after previously succeeding, reconnect after this many seconds.
    double pollingStallSeconds{2.5};

    // Trigger reconnect if getPose() returns false this many times in a row. Failures
    // during startup are expected while SLAM initializes, so they only count once the
    // connection has produced a valid pose or initialStreamTimeoutSeconds has passed.
    int maxConsecutivePoseFailures{200};
};

// Pure stall detector for an active Xvisio SLAM session.
// Distinguishes USB/SDK transport death (SLAM/IMU callbacks stop firing or getPose fails
// repeatedly) from benign camera occlusion (cameras blocked/dark while USB callbacks
// keep arriving).
class StreamWatchdog {
public:
    explicit StreamWatchdog(Config cfg = {}) : m_cfg(cfg) {}

    void Reset(double connectedAtSeconds) {
        m_connectedAt = connectedAtSeconds;
    }

    StallReason Evaluate(
        double nowSeconds,
        double lastCallbackSeconds,
        double lastImuCallbackSeconds,
        double lastValidPoseSeconds,
        int consecutivePoseFailures) const
    {
        const bool pastStartup = lastValidPoseSeconds > 0.0 || m_connectedAt <= 0.0 ||
            (nowSeconds - m_connectedAt) >= m_cfg.initialStreamTimeoutSeconds;
        if (pastStartup && consecutivePoseFailures >= m_cfg.maxConsecutivePoseFailures) {
            return StallReason::ConsecutivePoseFailures;
        }

        if (lastCallbackSeconds > 0.0 &&
            (nowSeconds - lastCallbackSeconds) >= m_cfg.callbackStallSeconds) {
            return StallReason::CallbackStalled;
        }

        if (lastImuCallbackSeconds > 0.0 &&
            (nowSeconds - lastImuCallbackSeconds) >= m_cfg.imuStallSeconds) {
            return StallReason::ImuCallbackStalled;
        }

        if (lastCallbackSeconds > 0.0 || lastImuCallbackSeconds > 0.0) {
            return StallReason::None;
        }

        // Neither SLAM nor IMU callback observed yet in this connection epoch.
        if (lastValidPoseSeconds > 0.0) {
            if ((nowSeconds - lastValidPoseSeconds) >= m_cfg.pollingStallSeconds) {
                return StallReason::NoInitialCallback;
            }
            return StallReason::None;
        }

        if (m_connectedAt > 0.0 && (nowSeconds - m_connectedAt) >= m_cfg.initialStreamTimeoutSeconds) {
            return StallReason::NoInitialCallback;
        }

        return StallReason::None;
    }

    static const char* ReasonString(StallReason reason) {
        switch (reason) {
        case StallReason::CallbackStalled: return "SLAM callback stalled";
        case StallReason::ImuCallbackStalled: return "IMU USB callback stalled";
        case StallReason::NoInitialCallback: return "no initial SLAM stream";
        case StallReason::ConsecutivePoseFailures: return "consecutive getPose failures";
        default: return "none";
        }
    }

private:
    Config m_cfg;
    double m_connectedAt{0.0};
};

} // namespace stream_watchdog
