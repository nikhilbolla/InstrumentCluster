#include "backend/WarningManager.h"

#include <QSignalSpy>

#include <gtest/gtest.h>

using cluster::backend::WarningManager;
namespace comm = cluster::comm;

namespace {
constexpr qint64 kDebounce = WarningManager::kDebounceMs;
constexpr qint64 kHalf = WarningManager::kBlinkHalfPeriodMs;
} // namespace

TEST(WarningManager, DebouncesFlagOnset) {
    WarningManager wm;
    comm::IndStatus ind;
    ind.seatbelt = true;
    wm.update(ind, 0);
    EXPECT_FALSE(wm.seatbelt()); // pending, not active

    wm.evaluate(kDebounce - 1);
    EXPECT_FALSE(wm.seatbelt());

    wm.evaluate(kDebounce);
    EXPECT_TRUE(wm.seatbelt());
    EXPECT_EQ(wm.primary(), WarningManager::Warning::Seatbelt);
}

TEST(WarningManager, ClearsImmediatelyOnFlagDrop) {
    WarningManager wm;
    comm::IndStatus ind;
    ind.checkEngine = true;
    wm.update(ind, 0);
    wm.evaluate(kDebounce);
    ASSERT_TRUE(wm.checkEngine());

    ind.checkEngine = false;
    wm.update(ind, kDebounce + 10);
    EXPECT_FALSE(wm.checkEngine()); // off-delay would hide a real recovery
    EXPECT_EQ(wm.primary(), WarningManager::Warning::None);
}

TEST(WarningManager, FlickeringFlagNeverActivates) {
    WarningManager wm;
    comm::IndStatus on;
    on.battery = true;
    const comm::IndStatus off;

    // 100 ms bursts: each rising edge restarts the on-delay.
    wm.update(on, 0);
    wm.update(off, 100);
    wm.update(on, 200);
    wm.update(off, 300);
    wm.update(on, 400);
    wm.evaluate(540); // 140 ms into the latest burst — still under debounce

    EXPECT_FALSE(wm.battery());
    EXPECT_EQ(wm.primary(), WarningManager::Warning::None);
}

TEST(WarningManager, ArbitratesPrimaryByPriority) {
    WarningManager wm;
    QSignalSpy primarySpy(&wm, &WarningManager::primaryChanged);

    comm::IndStatus ind;
    ind.battery = true;
    ind.lowFuel = true;
    wm.update(ind, 0);
    wm.evaluate(kDebounce);
    EXPECT_EQ(wm.primary(), WarningManager::Warning::Battery); // beats low fuel

    ind.seatbelt = true;
    wm.update(ind, 200);
    wm.evaluate(200 + kDebounce);
    EXPECT_EQ(wm.primary(), WarningManager::Warning::Seatbelt); // takes over

    ind.seatbelt = false;
    wm.update(ind, 400);
    EXPECT_EQ(wm.primary(), WarningManager::Warning::Battery); // falls back

    EXPECT_EQ(primarySpy.count(), 3);
    EXPECT_TRUE(wm.lowFuel()); // still active, just outranked
}

TEST(WarningManager, IndicatorLightsImmediatelyOnEngage) {
    WarningManager wm;
    comm::IndStatus ind;
    ind.turnLeft = true;
    wm.update(ind, 1000);

    EXPECT_TRUE(wm.leftIndicatorLit()); // no debounce on indicators
    EXPECT_FALSE(wm.rightIndicatorLit());
}

TEST(WarningManager, BlinkTogglesAtHalfPeriod) {
    WarningManager wm;
    comm::IndStatus ind;
    ind.turnLeft = true;
    wm.update(ind, 0);

    wm.evaluate(kHalf - 1);
    EXPECT_TRUE(wm.leftIndicatorLit());
    wm.evaluate(kHalf);
    EXPECT_FALSE(wm.leftIndicatorLit());
    wm.evaluate(2 * kHalf - 1);
    EXPECT_FALSE(wm.leftIndicatorLit());
    wm.evaluate(2 * kHalf);
    EXPECT_TRUE(wm.leftIndicatorLit());
}

TEST(WarningManager, HazardJoinsRunningRhythmInPhase) {
    WarningManager wm;
    comm::IndStatus ind;
    ind.turnLeft = true;
    wm.update(ind, 0);

    // Right joins mid-OFF-phase: it must not restart the epoch, so both
    // lamps stay dark together and relight together.
    ind.turnRight = true;
    wm.update(ind, kHalf + 50);
    EXPECT_FALSE(wm.leftIndicatorLit());
    EXPECT_FALSE(wm.rightIndicatorLit());

    wm.evaluate(2 * kHalf);
    EXPECT_TRUE(wm.leftIndicatorLit());
    EXPECT_TRUE(wm.rightIndicatorLit());
}

TEST(WarningManager, HighBeamFollowsFlagWithoutCadence) {
    WarningManager wm;
    comm::IndStatus ind;
    ind.highBeam = true;
    wm.update(ind, 0);
    EXPECT_TRUE(wm.highBeamOn());

    wm.evaluate(kHalf); // blink phase flip must not touch a steady lamp
    EXPECT_TRUE(wm.highBeamOn());

    ind.highBeam = false;
    wm.update(ind, 2 * kHalf);
    EXPECT_FALSE(wm.highBeamOn());
}

TEST(WarningManager, ClearAllExtinguishesEverything) {
    WarningManager wm;
    comm::IndStatus ind;
    ind.seatbelt = true;
    ind.lowFuel = true;
    ind.turnLeft = true;
    ind.highBeam = true;
    wm.update(ind, 0);
    wm.evaluate(kDebounce);
    ASSERT_TRUE(wm.seatbelt());
    ASSERT_TRUE(wm.leftIndicatorLit());

    wm.clearAll();

    EXPECT_FALSE(wm.seatbelt());
    EXPECT_FALSE(wm.lowFuel());
    EXPECT_FALSE(wm.leftIndicatorLit());
    EXPECT_FALSE(wm.highBeamOn());
    EXPECT_EQ(wm.primary(), WarningManager::Warning::None);
}
