#include "comm/FrameDecoder.h"

#include <algorithm>

namespace cluster::comm {
namespace {

// Catalog constants from docs/protocol.md §4. These numbers *are* the
// protocol: change them only together with the document and the simulator.
constexpr double kSpeedFactor = 0.01;
constexpr double kSpeedMaxKph = 300.0;
constexpr double kRpmFactor = 0.25;
constexpr double kRpmMax = 8000.0;
constexpr double kFuelFactor = 0.5;
constexpr double kFuelMaxPercent = 100.0;
constexpr double kCoolantOffsetC = -40.0;
constexpr double kCoolantMaxC = 215.0;
constexpr std::uint8_t kGearMaxRaw = 3;      // P R N D
constexpr std::uint8_t kDriveModeMaxRaw = 2; // Normal Eco Sport

// IND_STATUS bit positions (byte index / bit index, LSB = 0).
constexpr unsigned kBitTurnLeft = 0;
constexpr unsigned kBitTurnRight = 1;
constexpr unsigned kBitHighBeam = 2;
constexpr unsigned kBitSeatbelt = 0;
constexpr unsigned kBitCheckEngine = 1;
constexpr unsigned kBitBattery = 2;
constexpr unsigned kBitLowFuel = 3;

std::uint16_t readU16Be(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] << 8 | p[1]);
}

bool bitSet(std::uint8_t byte, unsigned bit) {
    return (byte >> bit) & 1u;
}

bool isCatalogId(std::uint16_t id) {
    return id == msg::kPtStatusId || id == msg::kBodyStatusId || id == msg::kIndStatusId;
}

PtStatus decodePt(const CanFrame& f) {
    PtStatus pt;
    pt.speedKph = std::clamp(readU16Be(&f.data[0]) * kSpeedFactor, 0.0, kSpeedMaxKph);
    pt.rpm = std::clamp(readU16Be(&f.data[2]) * kRpmFactor, 0.0, kRpmMax);
    if (f.data[4] <= kGearMaxRaw)
        pt.gear = static_cast<Gear>(f.data[4]);
    if (f.data[5] <= kDriveModeMaxRaw)
        pt.driveMode = static_cast<DriveMode>(f.data[5]);
    return pt;
}

BodyStatus decodeBody(const CanFrame& f) {
    BodyStatus body;
    body.fuelPercent = std::clamp(f.data[0] * kFuelFactor, 0.0, kFuelMaxPercent);
    // A u8 with factor 1 / offset -40 already lands inside [-40, 215]; the
    // clamp states the contract and survives a future change of signal width.
    body.coolantTempC = std::clamp(f.data[1] + kCoolantOffsetC, kCoolantOffsetC, kCoolantMaxC);
    return body;
}

IndStatus decodeInd(const CanFrame& f) {
    IndStatus ind;
    ind.turnLeft = bitSet(f.data[0], kBitTurnLeft);
    ind.turnRight = bitSet(f.data[0], kBitTurnRight);
    ind.highBeam = bitSet(f.data[0], kBitHighBeam);
    ind.seatbelt = bitSet(f.data[1], kBitSeatbelt);
    ind.checkEngine = bitSet(f.data[1], kBitCheckEngine);
    ind.battery = bitSet(f.data[1], kBitBattery);
    ind.lowFuel = bitSet(f.data[1], kBitLowFuel);
    // Reserved bits are deliberately not validated (protocol §3): a future
    // sender may assign them, and an old receiver must keep working.
    return ind;
}

} // namespace

DecodeResult decodeDatagram(const std::uint8_t* data, std::size_t size) {
    if (data == nullptr || size != CanFrame::kWireSize)
        return {DecodeStatus::MalformedDatagram, std::nullopt};

    CanFrame frame;
    frame.id = readU16Be(data + CanFrame::kIdOffset);
    frame.dlc = data[CanFrame::kDlcOffset];
    std::copy_n(data + CanFrame::kDataOffset, CanFrame::kMaxData, frame.data.begin());

    if (frame.id > CanFrame::kMaxStandardId)
        return {DecodeStatus::InvalidId, std::nullopt};
    if (!isCatalogId(frame.id))
        return {DecodeStatus::UnknownId, std::nullopt};
    if (frame.dlc != msg::kCatalogDlc)
        return {DecodeStatus::DlcMismatch, std::nullopt};

    switch (frame.id) {
    case msg::kPtStatusId:
        return {DecodeStatus::Ok, decodePt(frame)};
    case msg::kBodyStatusId:
        return {DecodeStatus::Ok, decodeBody(frame)};
    case msg::kIndStatusId:
        return {DecodeStatus::Ok, decodeInd(frame)};
    default: // unreachable: isCatalogId() filtered above
        return {DecodeStatus::UnknownId, std::nullopt};
    }
}

} // namespace cluster::comm
