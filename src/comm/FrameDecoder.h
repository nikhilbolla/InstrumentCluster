#pragma once

#include "comm/CanFrame.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

namespace cluster::comm {

// Wire enums — the values are the raw byte encodings from docs/protocol.md.
// The HMI layer exposes its own Q_ENUMs and maps explicitly: wire vocabulary
// and UI vocabulary must be able to evolve independently.
enum class Gear : std::uint8_t { Park = 0, Reverse = 1, Neutral = 2, Drive = 3 };
enum class DriveMode : std::uint8_t { Normal = 0, Eco = 1, Sport = 2 };

// 0x100 PT_STATUS
struct PtStatus {
    double speedKph = 0.0; // clamped to [0, 300]
    double rpm = 0.0;      // clamped to [0, 8000]
    // Enum signals carry per-signal validity: an undefined raw value yields
    // nullopt while the rest of the frame still applies (protocol §3).
    std::optional<Gear> gear;
    std::optional<DriveMode> driveMode;
};

// 0x200 BODY_STATUS
struct BodyStatus {
    double fuelPercent = 0.0;  // clamped to [0, 100]
    double coolantTempC = 0.0; // clamped to [-40, 215]
};

// 0x300 IND_STATUS
struct IndStatus {
    bool turnLeft = false; // commanded state; flash cadence is cluster-side
    bool turnRight = false;
    bool highBeam = false;
    bool seatbelt = false;
    bool checkEngine = false;
    bool battery = false;
    bool lowFuel = false;
};

using Message = std::variant<PtStatus, BodyStatus, IndStatus>;

// Mirrors the ordered validation rules of docs/protocol.md §2.
enum class DecodeStatus {
    Ok,
    MalformedDatagram, // size != 11 bytes
    InvalidId,         // identifier outside the 11-bit standard range
    UnknownId,         // well-formed ID we have no Rx mapping for — ignored, not an error
    DlcMismatch,       // DLC differs from the catalog definition for this ID
};

struct DecodeResult {
    DecodeStatus status = DecodeStatus::MalformedDatagram;
    std::optional<Message> message; // engaged iff status == Ok
};

// Single entry point: raw datagram in, validated and range-clamped typed
// message out. Deliberately pure C++17 with no Qt types — this is the layer
// most worth unit-testing, and the one a real project would reuse on the
// target (QNX/embedded) side.
[[nodiscard]] DecodeResult decodeDatagram(const std::uint8_t* data, std::size_t size);

} // namespace cluster::comm
