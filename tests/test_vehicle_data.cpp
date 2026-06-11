#include "backend/VehicleData.h"

#include <QSignalSpy>

#include <gtest/gtest.h>

#include <optional>

using cluster::backend::VehicleData;
namespace comm = cluster::comm;

namespace {

comm::PtStatus makePt(double speedKph, double rpm,
                      std::optional<comm::Gear> gear = comm::Gear::Park,
                      std::optional<comm::DriveMode> mode = comm::DriveMode::Normal) {
    comm::PtStatus pt;
    pt.speedKph = speedKph;
    pt.rpm = rpm;
    pt.gear = gear;
    pt.driveMode = mode;
    return pt;
}

} // namespace

TEST(VehicleData, BootsDegradedUntilBusProvesAlive) {
    const VehicleData vd;
    EXPECT_TRUE(vd.signalLost());
}

TEST(VehicleData, AppliesPowertrainMessage) {
    VehicleData vd;
    vd.applyMessage(makePt(88.5, 2500.0, comm::Gear::Drive, comm::DriveMode::Sport), 0);

    EXPECT_DOUBLE_EQ(vd.speedKph(), 88.5);
    EXPECT_DOUBLE_EQ(vd.rpm(), 2500.0);
    EXPECT_EQ(vd.gear(), VehicleData::Gear::Drive);
    EXPECT_EQ(vd.driveMode(), VehicleData::DriveMode::Sport);
    EXPECT_FALSE(vd.signalLost());
}

TEST(VehicleData, AppliesBodyMessage) {
    VehicleData vd;
    comm::BodyStatus body;
    body.fuelPercent = 71.0;
    body.coolantTempC = 90.0;
    vd.applyMessage(body, 0);

    EXPECT_DOUBLE_EQ(vd.fuelPercent(), 71.0);
    EXPECT_DOUBLE_EQ(vd.coolantTempC(), 90.0);
}

TEST(VehicleData, SuppressesRedundantNotifications) {
    VehicleData vd;
    QSignalSpy speedSpy(&vd, &VehicleData::speedKphChanged);
    QSignalSpy gearSpy(&vd, &VehicleData::gearChanged);

    vd.applyMessage(makePt(50.0, 1500.0, comm::Gear::Drive), 0);
    vd.applyMessage(makePt(50.0, 1500.0, comm::Gear::Drive), 20);

    // Identical consecutive frames must not wake QML bindings a second time.
    EXPECT_EQ(speedSpy.count(), 1);
    EXPECT_EQ(gearSpy.count(), 1);
}

TEST(VehicleData, KeepsLastValidGearAndModeWhileRestOfFrameApplies) {
    VehicleData vd;
    vd.applyMessage(makePt(10.0, 800.0, comm::Gear::Reverse, comm::DriveMode::Eco), 0);
    vd.applyMessage(makePt(12.0, 850.0, std::nullopt, std::nullopt), 20);

    EXPECT_EQ(vd.gear(), VehicleData::Gear::Reverse);
    EXPECT_EQ(vd.driveMode(), VehicleData::DriveMode::Eco);
    EXPECT_DOUBLE_EQ(vd.speedKph(), 12.0);
}

TEST(VehicleData, DeclaresLossAtTimeoutBoundaryAndZeroesMotionData) {
    VehicleData vd;
    QSignalSpy lostSpy(&vd, &VehicleData::signalLostChanged);
    vd.applyMessage(makePt(120.0, 3000.0, comm::Gear::Drive), 1000);
    ASSERT_FALSE(vd.signalLost());

    vd.evaluateLink(1000 + VehicleData::kLinkTimeoutMs - 1);
    EXPECT_FALSE(vd.signalLost());

    vd.evaluateLink(1000 + VehicleData::kLinkTimeoutMs);
    EXPECT_TRUE(vd.signalLost());
    EXPECT_DOUBLE_EQ(vd.speedKph(), 0.0); // needles fall to rest,
    EXPECT_DOUBLE_EQ(vd.rpm(), 0.0);      // never freeze stale motion data
    EXPECT_EQ(vd.gear(), VehicleData::Gear::Drive); // non-motion state is kept
    EXPECT_EQ(lostSpy.count(), 2); // recovered on frame, lost on timeout
}

TEST(VehicleData, RecoversWithFreshDataAfterLoss) {
    VehicleData vd;
    vd.applyMessage(makePt(120.0, 3000.0), 0);
    vd.evaluateLink(VehicleData::kLinkTimeoutMs);
    ASSERT_TRUE(vd.signalLost());

    vd.applyMessage(makePt(60.0, 2000.0), 600);
    EXPECT_FALSE(vd.signalLost());
    EXPECT_DOUBLE_EQ(vd.speedKph(), 60.0);
}

TEST(VehicleData, IndStatusFeedsWarningLayer) {
    VehicleData vd;
    comm::IndStatus ind;
    ind.highBeam = true;
    vd.applyMessage(ind, 0);

    EXPECT_TRUE(vd.warnings()->highBeamOn());
}

TEST(VehicleData, SignalLossClearsActiveLamps) {
    VehicleData vd;
    comm::IndStatus ind;
    ind.seatbelt = true;
    vd.applyMessage(ind, 0);
    vd.warnings()->evaluate(cluster::backend::WarningManager::kDebounceMs);
    ASSERT_TRUE(vd.warnings()->seatbelt());

    vd.evaluateLink(VehicleData::kLinkTimeoutMs); // -> lost
    ASSERT_TRUE(vd.signalLost());
    EXPECT_FALSE(vd.warnings()->seatbelt()); // no stale lamp looks alive
    EXPECT_EQ(vd.warnings()->primary(), cluster::backend::WarningManager::Warning::None);
}

TEST(VehicleData, AnyCatalogMessageRefreshesTheLink) {
    VehicleData vd;
    // Indicator content is consumed by the warning layer (later stage), but
    // the frame must already count as proof of a live bus.
    vd.applyMessage(comm::IndStatus{}, 0);
    EXPECT_FALSE(vd.signalLost());

    vd.evaluateLink(VehicleData::kLinkTimeoutMs - 1);
    EXPECT_FALSE(vd.signalLost());
}
