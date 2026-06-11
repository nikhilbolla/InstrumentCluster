#include "comm/FrameDecoder.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <vector>

using namespace cluster::comm;

namespace {

// Builds a full 11-byte datagram; a payload shorter than 8 bytes is
// zero-padded, mirroring how the simulator fills reserved bytes.
std::vector<std::uint8_t> makeDatagram(std::uint16_t id, std::uint8_t dlc,
                                       std::initializer_list<std::uint8_t> payload = {}) {
    std::vector<std::uint8_t> d;
    d.push_back(static_cast<std::uint8_t>(id >> 8));
    d.push_back(static_cast<std::uint8_t>(id & 0xFF));
    d.push_back(dlc);
    d.insert(d.end(), payload.begin(), payload.end());
    d.resize(CanFrame::kWireSize, 0x00);
    return d;
}

DecodeResult decode(const std::vector<std::uint8_t>& d) {
    return decodeDatagram(d.data(), d.size());
}

} // namespace

TEST(FrameDecoder, DecodesWorkedExampleFromProtocolDoc) {
    // docs/protocol.md §7: 88.5 km/h, 2500 rpm, gear D, Sport mode.
    const std::uint8_t raw[] = {0x01, 0x00, 0x08, 0x22, 0x92, 0x27, 0x10, 0x03, 0x02, 0x00, 0x00};
    const DecodeResult result = decodeDatagram(raw, sizeof raw);

    ASSERT_EQ(result.status, DecodeStatus::Ok);
    ASSERT_TRUE(std::holds_alternative<PtStatus>(*result.message));
    const auto& pt = std::get<PtStatus>(*result.message);
    EXPECT_DOUBLE_EQ(pt.speedKph, 88.5);
    EXPECT_DOUBLE_EQ(pt.rpm, 2500.0);
    EXPECT_EQ(pt.gear, Gear::Drive);
    EXPECT_EQ(pt.driveMode, DriveMode::Sport);
}

TEST(FrameDecoder, RejectsDatagramWithWrongSize) {
    for (const std::size_t size : {std::size_t{0}, std::size_t{10}, std::size_t{12}}) {
        const std::vector<std::uint8_t> d(size, 0x00);
        const DecodeResult result = decodeDatagram(d.data(), d.size());
        EXPECT_EQ(result.status, DecodeStatus::MalformedDatagram) << "size=" << size;
        EXPECT_FALSE(result.message.has_value());
    }
}

TEST(FrameDecoder, RejectsIdOutsideStandardRange) {
    const DecodeResult result = decode(makeDatagram(0x800, msg::kCatalogDlc));
    EXPECT_EQ(result.status, DecodeStatus::InvalidId);
    EXPECT_FALSE(result.message.has_value());
}

TEST(FrameDecoder, IgnoresWellFormedUnknownId) {
    const DecodeResult result = decode(makeDatagram(0x123, msg::kCatalogDlc));
    EXPECT_EQ(result.status, DecodeStatus::UnknownId);
    EXPECT_FALSE(result.message.has_value());
}

TEST(FrameDecoder, RejectsDlcMismatch) {
    const DecodeResult result = decode(makeDatagram(msg::kPtStatusId, 7));
    EXPECT_EQ(result.status, DecodeStatus::DlcMismatch);
    EXPECT_FALSE(result.message.has_value());
}

TEST(FrameDecoder, ClampsSpeedAndRpmAboveCatalogMax) {
    const DecodeResult result =
        decode(makeDatagram(msg::kPtStatusId, msg::kCatalogDlc, {0xFF, 0xFF, 0xFF, 0xFF}));

    ASSERT_EQ(result.status, DecodeStatus::Ok);
    const auto& pt = std::get<PtStatus>(*result.message);
    EXPECT_DOUBLE_EQ(pt.speedKph, 300.0); // raw 65535 * 0.01 = 655.35 -> clamp
    EXPECT_DOUBLE_EQ(pt.rpm, 8000.0);     // raw 65535 * 0.25 = 16383.75 -> clamp
}

TEST(FrameDecoder, AcceptsValuesAtCatalogMaxBoundary) {
    // speed raw 30000 = 0x7530 -> exactly 300 km/h; rpm raw 32000 = 0x7D00 -> 8000 rpm
    const DecodeResult result =
        decode(makeDatagram(msg::kPtStatusId, msg::kCatalogDlc, {0x75, 0x30, 0x7D, 0x00}));

    ASSERT_EQ(result.status, DecodeStatus::Ok);
    const auto& pt = std::get<PtStatus>(*result.message);
    EXPECT_DOUBLE_EQ(pt.speedKph, 300.0);
    EXPECT_DOUBLE_EQ(pt.rpm, 8000.0);
}

TEST(FrameDecoder, UndefinedGearAndModeAreInvalidPerSignal) {
    // 16 km/h (raw 1600 = 0x0640), 625 rpm (raw 2500 = 0x09C4), gear 7, mode 9:
    // the enum signals must come back empty while speed/rpm still decode.
    const DecodeResult result = decode(
        makeDatagram(msg::kPtStatusId, msg::kCatalogDlc, {0x06, 0x40, 0x09, 0xC4, 0x07, 0x09}));

    ASSERT_EQ(result.status, DecodeStatus::Ok);
    const auto& pt = std::get<PtStatus>(*result.message);
    EXPECT_FALSE(pt.gear.has_value());
    EXPECT_FALSE(pt.driveMode.has_value());
    EXPECT_DOUBLE_EQ(pt.speedKph, 16.0);
    EXPECT_DOUBLE_EQ(pt.rpm, 625.0);
}

TEST(FrameDecoder, BodyAppliesScalingAndOffset) {
    // fuel raw 142 * 0.5 = 71 %, coolant raw 130 - 40 = 90 degC
    const DecodeResult result =
        decode(makeDatagram(msg::kBodyStatusId, msg::kCatalogDlc, {142, 130}));

    ASSERT_EQ(result.status, DecodeStatus::Ok);
    ASSERT_TRUE(std::holds_alternative<BodyStatus>(*result.message));
    const auto& body = std::get<BodyStatus>(*result.message);
    EXPECT_DOUBLE_EQ(body.fuelPercent, 71.0);
    EXPECT_DOUBLE_EQ(body.coolantTempC, 90.0);
}

TEST(FrameDecoder, BodyHandlesRangeExtremes) {
    // fuel raw 255 * 0.5 = 127.5 -> clamped to 100 %; coolant raw 255 - 40 = 215 (boundary)
    const DecodeResult atMax = decode(makeDatagram(msg::kBodyStatusId, msg::kCatalogDlc, {255, 255}));
    ASSERT_EQ(atMax.status, DecodeStatus::Ok);
    EXPECT_DOUBLE_EQ(std::get<BodyStatus>(*atMax.message).fuelPercent, 100.0);
    EXPECT_DOUBLE_EQ(std::get<BodyStatus>(*atMax.message).coolantTempC, 215.0);

    // coolant raw 0 -> -40 degC, the catalog minimum
    const DecodeResult atMin = decode(makeDatagram(msg::kBodyStatusId, msg::kCatalogDlc, {0, 0}));
    ASSERT_EQ(atMin.status, DecodeStatus::Ok);
    EXPECT_DOUBLE_EQ(std::get<BodyStatus>(*atMin.message).coolantTempC, -40.0);
}

TEST(FrameDecoder, IndUnpacksFlagPattern) {
    // byte0 = 0b101: left + high beam, no right; byte1 = 0b1010: check engine + low fuel
    const DecodeResult result =
        decode(makeDatagram(msg::kIndStatusId, msg::kCatalogDlc, {0x05, 0x0A}));

    ASSERT_EQ(result.status, DecodeStatus::Ok);
    ASSERT_TRUE(std::holds_alternative<IndStatus>(*result.message));
    const auto& ind = std::get<IndStatus>(*result.message);
    EXPECT_TRUE(ind.turnLeft);
    EXPECT_FALSE(ind.turnRight);
    EXPECT_TRUE(ind.highBeam);
    EXPECT_FALSE(ind.seatbelt);
    EXPECT_TRUE(ind.checkEngine);
    EXPECT_FALSE(ind.battery);
    EXPECT_TRUE(ind.lowFuel);
}

TEST(FrameDecoder, IndIgnoresReservedBits) {
    // Only reserved bits set: every defined flag must stay false so that a
    // future sender extension cannot light lamps on an old receiver.
    const DecodeResult result =
        decode(makeDatagram(msg::kIndStatusId, msg::kCatalogDlc, {0xF8, 0xF0}));

    ASSERT_EQ(result.status, DecodeStatus::Ok);
    const auto& ind = std::get<IndStatus>(*result.message);
    EXPECT_FALSE(ind.turnLeft || ind.turnRight || ind.highBeam || ind.seatbelt ||
                 ind.checkEngine || ind.battery || ind.lowFuel);
}
