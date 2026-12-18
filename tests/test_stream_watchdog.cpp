#include "../Driver/StreamWatchdog.h"
#include <cassert>
#include <iostream>

int main() {
    using stream_watchdog::StallReason;
    using stream_watchdog::StreamWatchdog;

    // 1. Healthy callback stream: even if visual tracking is occluded (no recent valid pose),
    //    active IMU/SLAM callbacks must NOT trigger a reconnect.
    {
        StreamWatchdog wd;
        wd.Reset(100.0);
        assert(wd.Evaluate(101.0, 100.99, 100.99, 100.99, 0) == StallReason::None);
        assert(wd.Evaluate(120.0, 119.99, 119.99, 101.0, 0) == StallReason::None);
    }

    // 2. USB disconnect mid-session: SLAM callbacks stop arriving -> CallbackStalled.
    {
        StreamWatchdog wd;
        wd.Reset(100.0);
        assert(wd.Evaluate(110.0, 108.0, 108.0, 108.0, 0) == StallReason::None);   // 2.0s < 2.5s
        assert(wd.Evaluate(110.6, 108.0, 108.0, 108.0, 0) == StallReason::CallbackStalled);
    }

    // 3. Motionless/desk startup: SLAM callback hasn't fired yet, IMU USB callback IS firing,
    //    then USB disconnects -> ImuCallbackStalled triggers recovery.
    {
        StreamWatchdog wd;
        wd.Reset(100.0);
        assert(wd.Evaluate(110.0, 0.0, 109.99, 109.99, 0) == StallReason::None);
        assert(wd.Evaluate(112.6, 0.0, 109.99, 112.5, 0) == StallReason::ImuCallbackStalled);
    }

    // 4. Startup where neither callback nor poses arrive -> NoInitialCallback.
    {
        StreamWatchdog wd;
        wd.Reset(50.0);
        assert(wd.Evaluate(54.9, 0.0, 0.0, 0.0, 0) == StallReason::None);
        assert(wd.Evaluate(55.1, 0.0, 0.0, 0.0, 0) == StallReason::NoInitialCallback);
    }

    // 5. Polling-only firmware (no callbacks, valid poses arriving): healthy while poses arrive,
    //    triggers reconnect if valid poses stop for pollingStallSeconds.
    {
        StreamWatchdog wd;
        wd.Reset(50.0);
        assert(wd.Evaluate(60.0, 0.0, 0.0, 59.5, 0) == StallReason::None);
        assert(wd.Evaluate(62.1, 0.0, 0.0, 59.5, 0) == StallReason::NoInitialCallback);
    }

    // 6. Consecutive getPose failures trigger immediate reconnect.
    {
        StreamWatchdog wd;
        wd.Reset(10.0);
        assert(wd.Evaluate(10.5, 10.49, 10.49, 10.49, 199) == StallReason::None);
        assert(wd.Evaluate(10.5, 10.49, 10.49, 10.49, 200) == StallReason::ConsecutivePoseFailures);
    }

    // 7. getPose failures while SLAM is still initializing (callbacks arriving, no valid pose
    //    yet) must not tear the session down; after the startup grace they do.
    {
        StreamWatchdog wd;
        wd.Reset(10.0);
        assert(wd.Evaluate(11.0, 10.99, 0.0, 0.0, 200) == StallReason::None);
        assert(wd.Evaluate(14.9, 14.89, 0.0, 0.0, 5000) == StallReason::None);
        assert(wd.Evaluate(15.1, 15.09, 0.0, 0.0, 5000) == StallReason::ConsecutivePoseFailures);
        // A reconnect starts a new grace period.
        wd.Reset(16.0);
        assert(wd.Evaluate(17.0, 16.99, 0.0, 0.0, 200) == StallReason::None);
    }

    // 8. Reset clears previous epoch timestamp cleanly.
    {
        StreamWatchdog wd;
        wd.Reset(10.0);
        assert(wd.Evaluate(20.0, 0.0, 0.0, 0.0, 0) == StallReason::NoInitialCallback);
        wd.Reset(20.0);
        assert(wd.Evaluate(21.0, 0.0, 0.0, 0.0, 0) == StallReason::None);
    }

    std::cout << "stream_watchdog_tests passed\n";
    return 0;
}
