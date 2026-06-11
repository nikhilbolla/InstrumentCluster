#!/usr/bin/env python3
"""Vehicle simulator for the Qt instrument cluster.

Drives a scripted ~96 s trip in a loop — park, reverse out, city traffic,
a right turn, a night highway stretch in Sport, a hazard stop, return —
and publishes the resulting vehicle state as CAN-style frames over UDP per
docs/protocol.md (PT_STATUS @ 20 ms, BODY_STATUS / IND_STATUS @ 100 ms).

Each loop is a fresh short trip (the seatbelt nag repeats); persistent
effects run across loops: coolant warms up once, fuel drains continuously
(rate accelerated for demo liveliness — start lower with --fuel to see the
low-fuel warning sooner), and two one-shot fault events fire on the first
run: check engine at 2:30, charging fault at 4:00.

Standard library only. The optional --can flag mirrors every frame onto a
Linux SocketCAN interface through the stdlib AF_CAN support, so identical
traffic can be inspected with candump/cansniffer while the cluster runs
from UDP.
"""

from __future__ import annotations

import argparse
import math
import socket
import struct
import sys
import time
from bisect import bisect
from dataclasses import dataclass

# --- Protocol constants (docs/protocol.md §4 — change only with the doc) ---

PT_STATUS_ID = 0x100
BODY_STATUS_ID = 0x200
IND_STATUS_ID = 0x300
CATALOG_DLC = 8

SPEED_FACTOR = 0.01  # km/h per bit
RPM_FACTOR = 0.25  # rpm per bit
FUEL_FACTOR = 0.5  # % per bit
COOLANT_OFFSET_C = -40

PT_PERIOD_S = 0.020
SLOW_PERIOD_TICKS = 5  # BODY/IND every 5th powertrain tick = 100 ms

IND_TURN_LEFT = 0x01
IND_TURN_RIGHT = 0x02
IND_HIGH_BEAM = 0x04
WARN_SEATBELT = 0x01
WARN_CHECK_ENGINE = 0x02
WARN_BATTERY = 0x04
WARN_LOW_FUEL = 0x08

GEAR_CODE = {"P": 0, "R": 1, "N": 2, "D": 3}
MODE_NORMAL, MODE_ECO, MODE_SPORT = 0, 1, 2

# --- Drive cycle -----------------------------------------------------------


@dataclass(frozen=True)
class Segment:
    """One stretch of the scripted trip; speed ramps linearly v0 -> v1."""

    start: float
    end: float
    v0: float
    v1: float
    gear: str
    mode: int = MODE_NORMAL
    left: bool = False
    right: bool = False
    high_beam: bool = False


DRIVE_CYCLE = (
    Segment(0, 6, 0, 0, "P"),                                  # key on, idle
    Segment(6, 9, 0, 6, "R"),                                  # back out
    Segment(9, 11, 6, 0, "R"),
    Segment(11, 12, 0, 0, "N"),                                # select D
    Segment(12, 18, 0, 50, "D", left=True),                    # pull out
    Segment(18, 30, 50, 52, "D", mode=MODE_ECO),               # city cruise
    Segment(30, 33, 52, 28, "D", mode=MODE_ECO, right=True),   # right turn
    Segment(33, 36, 28, 30, "D", mode=MODE_ECO),
    Segment(36, 46, 30, 118, "D", mode=MODE_SPORT),            # highway merge
    Segment(46, 64, 118, 122, "D", mode=MODE_SPORT, high_beam=True),
    Segment(64, 72, 122, 45, "D"),                             # exit ramp
    Segment(72, 76, 45, 0, "D", right=True),                   # pull over
    Segment(76, 82, 0, 0, "N", left=True, right=True),         # hazard stop
    Segment(82, 88, 0, 55, "D", left=True),                    # rejoin
    Segment(88, 94, 55, 0, "D"),                               # arrive
    Segment(94, 96, 0, 0, "P"),                                # park
)
CYCLE_LENGTH = DRIVE_CYCLE[-1].end

IDLE_RPM = 800.0
UPSHIFT_KPH = (20.0, 40.0, 65.0, 95.0)  # upshift thresholds -> 5 gears
RPM_PER_KPH = (110.0, 68.0, 46.0, 33.0, 26.0)  # engine speed per km/h in gear


def engine_rpm(speed: float, gear: str, lt: float) -> float:
    """RPM from road speed via gear ratios, so upshifts pop on the tacho."""
    wobble = 25.0 * math.sin(lt * 9.0)
    if gear == "D" and speed > 1.0:
        ratio = RPM_PER_KPH[bisect(UPSHIFT_KPH, speed)]
        return max(IDLE_RPM, speed * ratio) + wobble
    if gear == "R" and speed > 0.5:
        return IDLE_RPM + speed * 130.0 + wobble
    return IDLE_RPM + wobble


@dataclass
class Outputs:
    speed: float
    rpm: float
    gear: str
    mode: int
    fuel: float
    coolant: float
    ind_bits: int
    warn_bits: int


class Vehicle:
    """Holds the state that persists across drive-cycle loops."""

    def __init__(self, fuel: float):
        self.fuel = fuel
        self.coolant = 22.0  # ambient cold start
        self.low_fuel = False

    def advance(self, t: float, dt: float) -> Outputs:
        lt = t % CYCLE_LENGTH
        seg = next(s for s in DRIVE_CYCLE if s.start <= lt < s.end)
        u = (lt - seg.start) / (seg.end - seg.start)
        speed = seg.v0 + (seg.v1 - seg.v0) * u
        if speed > 10.0:
            speed += 1.0 * math.sin(lt * 1.7)  # light traffic jitter
        rpm = engine_rpm(speed, seg.gear, lt)

        # First-order warm-up toward a load-dependent operating point, and
        # consumption scaled by engine speed (accelerated for the demo).
        target = 90.0 + (rpm - 2000.0) * 0.001
        self.coolant += (target - self.coolant) * dt / 60.0
        self.fuel = max(0.0, self.fuel - dt * (0.012 + rpm * 2.8e-5))
        # ECU-side low-fuel decision with hysteresis (protocol §4): the
        # lamp must not chatter as fuel sloshes around the threshold.
        self.low_fuel = self.fuel < (12.0 if self.low_fuel else 10.0)

        ind = (IND_TURN_LEFT if seg.left else 0) \
            | (IND_TURN_RIGHT if seg.right else 0) \
            | (IND_HIGH_BEAM if seg.high_beam else 0)
        warn = 0
        if lt < 5.0:
            warn |= WARN_SEATBELT  # nag until the driver buckles
        if 150.0 <= t < 210.0:
            warn |= WARN_CHECK_ENGINE
        if 240.0 <= t < 270.0:
            warn |= WARN_BATTERY
        if self.low_fuel:
            warn |= WARN_LOW_FUEL
        return Outputs(speed, rpm, seg.gear, seg.mode, self.fuel, self.coolant, ind, warn)


# --- Encoding and transports ------------------------------------------------


def clamped(value: float, lo: int, hi: int) -> int:
    return max(lo, min(hi, round(value)))


def pt_payload(o: Outputs) -> bytes:
    return struct.pack(
        ">HHBB2x",
        clamped(o.speed / SPEED_FACTOR, 0, 0xFFFF),
        clamped(o.rpm / RPM_FACTOR, 0, 0xFFFF),
        GEAR_CODE[o.gear],
        o.mode,
    )


def body_payload(o: Outputs) -> bytes:
    return struct.pack(
        ">BB6x",
        clamped(o.fuel / FUEL_FACTOR, 0, 0xFF),
        clamped(o.coolant - COOLANT_OFFSET_C, 0, 0xFF),
    )


def ind_payload(o: Outputs) -> bytes:
    return struct.pack(">BB6x", o.ind_bits, o.warn_bits)


class UdpTransport:
    """Primary transport: one 11-byte frame per datagram (protocol §2)."""

    def __init__(self, host: str, port: int):
        self._sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self._addr = (host, port)
        self.label = f"udp://{host}:{port}"

    def send(self, can_id: int, data: bytes) -> None:
        self._sock.sendto(struct.pack(">HB", can_id, CATALOG_DLC) + data, self._addr)


class SocketCanTransport:
    """Optional mirror onto a Linux SocketCAN interface (e.g. vcan0).

    Uses the standard library's AF_CAN support — no python-can dependency.
    The cluster never reads this; it exists so the identical traffic can be
    watched with candump while the cluster runs from UDP.
    """

    _FRAME_FMT = "<IB3x8s"  # struct can_frame: id, dlc, padding, data

    def __init__(self, interface: str):
        if not hasattr(socket, "AF_CAN"):
            sys.exit("SocketCAN is only available on Linux")
        try:
            self._sock = socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
            self._sock.bind((interface,))
        except OSError as err:
            sys.exit(
                f"cannot open {interface!r}: {err}\n"
                "hint: sudo modprobe vcan && "
                "sudo ip link add dev vcan0 type vcan && "
                "sudo ip link set up vcan0"
            )
        self.label = f"socketcan://{interface}"

    def send(self, can_id: int, data: bytes) -> None:
        self._sock.send(struct.pack(self._FRAME_FMT, can_id, CATALOG_DLC, data))


# --- Main loop ---------------------------------------------------------------


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="CAN-over-UDP vehicle simulator for the instrument cluster",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter,
    )
    parser.add_argument("--host", default="127.0.0.1", help="cluster address")
    parser.add_argument("--port", type=int, default=18888, help="cluster UDP port")
    parser.add_argument("--can", metavar="IFACE",
                        help="also mirror frames to a SocketCAN interface (e.g. vcan0)")
    parser.add_argument("--fuel", type=float, default=58.0,
                        help="initial fuel level in percent")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    transports = [UdpTransport(args.host, args.port)]
    if args.can:
        transports.append(SocketCanTransport(args.can))
    print("publishing to " + " + ".join(t.label for t in transports))
    print(f"drive cycle: {CYCLE_LENGTH:.0f} s loop — Ctrl+C to stop")

    vehicle = Vehicle(fuel=max(0.0, min(100.0, args.fuel)))
    t0 = time.monotonic()
    tick = 0
    try:
        while True:
            # Deadline-based schedule: sleeping the *remaining* time per slot
            # keeps the long-run rate at exactly 50 Hz instead of drifting by
            # the loop's own processing time.
            deadline = t0 + tick * PT_PERIOD_S
            delay = deadline - time.monotonic()
            if delay > 0:
                time.sleep(delay)
            t = time.monotonic() - t0

            out = vehicle.advance(t, PT_PERIOD_S)
            for transport in transports:
                transport.send(PT_STATUS_ID, pt_payload(out))
                if tick % SLOW_PERIOD_TICKS == 0:
                    transport.send(BODY_STATUS_ID, body_payload(out))
                if tick % SLOW_PERIOD_TICKS == 2:  # staggered like a schedule table
                    transport.send(IND_STATUS_ID, ind_payload(out))

            if tick % 25 == 0:
                print(
                    f"\r t={t:6.1f}s  {out.speed:5.1f} km/h  {out.rpm:4.0f} rpm"
                    f"  gear {out.gear}  fuel {out.fuel:4.1f}%"
                    f"  coolant {out.coolant:5.1f} degC ",
                    end="", flush=True,
                )
            tick += 1
    except KeyboardInterrupt:
        print("\nsimulator stopped")
    return 0


if __name__ == "__main__":
    sys.exit(main())
