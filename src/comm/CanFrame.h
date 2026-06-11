#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace cluster::comm {

// One classic CAN 2.0A data frame as carried by the simulator's transport.
// Wire layout per docs/protocol.md §2: exactly one frame per UDP datagram,
// fixed 11 bytes — u16 big-endian identifier | u8 DLC | 8 data bytes.
struct CanFrame {
    static constexpr std::size_t kWireSize = 11;
    static constexpr std::size_t kMaxData = 8;
    static constexpr std::uint16_t kMaxStandardId = 0x7FF; // 11-bit identifier space

    static constexpr std::size_t kIdOffset = 0;
    static constexpr std::size_t kDlcOffset = 2;
    static constexpr std::size_t kDataOffset = 3;

    std::uint16_t id = 0;
    std::uint8_t dlc = 0;
    std::array<std::uint8_t, kMaxData> data{};
};

// Receive catalog, docs/protocol.md §4. All cluster-relevant messages use
// the full 8-byte payload; bytes beyond the defined signals are reserved.
namespace msg {
inline constexpr std::uint16_t kPtStatusId = 0x100;   // speed, rpm, gear, drive mode @ 20 ms
inline constexpr std::uint16_t kBodyStatusId = 0x200; // fuel, coolant temperature   @ 100 ms
inline constexpr std::uint16_t kIndStatusId = 0x300;  // indicators + warning lamps  @ 100 ms
inline constexpr std::uint8_t kCatalogDlc = 8;
} // namespace msg

} // namespace cluster::comm
