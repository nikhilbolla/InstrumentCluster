# Instrument Cluster Simulator

<!-- After pushing, replace OWNER below to activate the badge: -->
<!-- [![CI](https://github.com/OWNER/InstrumentCluster/actions/workflows/ci.yml/badge.svg)](https://github.com/OWNER/InstrumentCluster/actions/workflows/ci.yml) -->

A digital car instrument cluster for desktop Linux: **Qt 6 / QML** front end,
**C++17** backend, fed by a **Python vehicle simulator** over a CAN-style UDP
protocol — structured the way a production HMI ↔ ECU pipeline is layered.

Animated speedometer and tachometer, state-machine-driven telltales with
priority arbitration, gear / drive-mode display, fuel and coolant bars,
day/night theming, and a timeout-based **NO SIGNAL** degraded state when the
data feed dies.

## Screenshots

> _Pending — capture day mode, night mode and the signal-lost state into
> `docs/screenshots/` and replace this block:_
<!--
![Day mode](docs/screenshots/day.png)
![Night mode](docs/screenshots/night.png)
![Signal lost](docs/screenshots/no-signal.png)
-->

## Architecture

```mermaid
flowchart LR
    SIM["sim/cluster_sim.py<br/>scripted drive cycle"] -->|"UDP :18888<br/>11-byte CAN frames<br/>50 / 10 Hz"| RX["UdpReceiver<br/>QUdpSocket, event-driven"]
    RX -->|raw datagrams| DEC["FrameDecoder<br/>pure C++17: validate,<br/>scale, clamp"]
    DEC -->|typed messages| BE["VehicleData + WarningManager<br/>Q_PROPERTY model, link watchdog,<br/>debounce + priority state machine"]
    BE -->|"qmlRegisterSingletonInstance<br/>property bindings only"| UI["Cluster.Ui QML module<br/>gauges, telltales — no logic"]
```

| Layer | Directory | Role | Depends on |
|---|---|---|---|
| Simulator | `sim/` | scripted vehicle, publishes frames | nothing (stdlib Python) |
| Comm | `src/comm/` | UDP receive, frame validation/decoding | Qt Network |
| Backend | `src/backend/` | vehicle model, watchdog, warning state machine | comm |
| UI | `qml/` | rendering and bindings, zero business logic | backend (read-only) |

The dependency rule is strict and one-directional: `comm` knows nothing about
`backend`, `backend` knows nothing about QML, and QML never computes vehicle
state. The wire protocol — message catalog, scaling, validation rules, DBC
mapping — is specified in [docs/protocol.md](docs/protocol.md), which decoder,
simulator and tests all implement.

## Building and running

### Prerequisites

Ubuntu 24.04 (or any distro with Qt ≥ 6.4; the Qt online installer works too):

```bash
sudo apt install build-essential cmake ninja-build \
    qt6-base-dev qt6-declarative-dev libgl1-mesa-dev \
    qml6-module-qtquick qml6-module-qtquick-window libqt6svg6
```

### Build and test

```bash
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure   # 34 tests
```

The code is fully portable; on **Windows** (Qt online installer, MinGW kit)
the same steps work with the kit spelled out — verified on Qt 6.11 / GCC 13:

```powershell
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_PREFIX_PATH=C:/Qt/<version>/mingw_64 `
    -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe `
    -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe
```

(The SocketCAN mirror below is the one Linux-only feature; everything else,
simulator included, runs on both.)

### Run

```bash
# terminal 1 — the cluster (shows NO SIGNAL until data arrives; intended)
./build/src/instrument_cluster

# terminal 2 — the vehicle
python3 sim/cluster_sim.py
```

The simulator loops a ~96 s trip: reverse out, city driving in Eco, a night
highway stretch in Sport with high beam, a hazard stop, return and park.
Useful switches: `--fuel 9` starts with the low-fuel warning active,
`--port` matches the cluster's `--port`. In the cluster window, `T` toggles
day/night. Kill the simulator to see the watchdog declare signal loss within
500 ms; restart it for instant recovery.

### Optional: watch the frames as real CAN traffic

The simulator can mirror identical frames onto a virtual SocketCAN interface
(stdlib `AF_CAN`, no python-can needed):

```bash
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set up vcan0

python3 sim/cluster_sim.py --can vcan0   # cluster still reads UDP
candump vcan0                            # from can-utils
```

## Design decisions

- **UDP, not TCP.** CAN is connectionless broadcast: senders fire cyclically
  and never retransmit, and a receiver always wants the *newest* value. TCP
  would replay stale speed after a stall; with UDP a lost datagram is exactly
  one lost frame, replaced 20–100 ms later by the next cycle.
- **The decoder is framework-free C++17.** `FrameDecoder` is a pure function
  from bytes to typed, range-clamped messages (`std::variant`), unit-testable
  without an event loop and reusable on an embedded target. Qt appears only
  at the socket boundary, and that adapter stays thin enough to need just
  three loopback tests.
- **`qmlRegisterSingletonInstance` instead of a context property or
  `qmlRegisterType`.** The model must be constructed and wired to the
  receiver in C++ before QML sees it (rules out QML-side construction), and
  context properties are stringly-typed and discouraged in Qt 6. The
  singleton-instance API is typed, importable and tooling-visible: C++ owns
  the object, QML observes it.
- **Time is injected everywhere.** `applyMessage()/evaluateLink()/update()/
  evaluate()` take monotonic milliseconds; `QTimer`s exist only in
  `main.cpp`. Every state machine is tested with literal timestamps — the
  500 ms watchdog boundary and the 150 ms debounce are asserted exactly,
  with zero sleeps in the suite.
- **Per-signal validity.** Numeric signals clamp to catalog range; enum
  signals (gear, drive mode) reject undefined encodings and keep the last
  valid value — clamping would invent a state — while the rest of the frame
  still applies.
- **Gauge rendering splits face from needle.** The dial face is a Canvas
  rasterized only on resize or theme change; the needle is a scene-graph
  `Rotation` driven by `SmoothedAnimation`, which chases a 50 Hz target at
  constant velocity without the restart artifacts of duration-based
  animations. Steady-state value updates rasterize nothing.
- **The cluster owns the flash cadence.** The bus carries commanded
  indicator state (BCM-style); the cluster flashes at 86/min (inside UNECE
  R48's 90 ± 30), lamp ON at the engage edge, hazard joining mid-rhythm
  inherits the phase. 350 ms is a multiple of the single 50 ms evaluation
  heartbeat, so the cadence never jitters.
- **Degradation is honest.** The model boots in signal-lost until the bus
  proves alive; on timeout the needles fall to rest, lamps clear and an
  overlay says so — stale data presented as live is worse than admitting
  loss.
- **GTest is pinned via FetchContent** (URL + SHA256), so every developer
  machine and CI build the identical test stack with no system package
  drift.

Known simplifications are documented in
[docs/protocol.md §8](docs/protocol.md) — per-message timeouts, E2E
counters/CRC, SNA sentinels — each with its production counterpart, as a
deliberate scope line rather than an omission.

## Repository layout

```
├── docs/protocol.md      # wire protocol: catalog, validation, DBC mapping
├── sim/cluster_sim.py    # vehicle simulator (stdlib only)
├── src/
│   ├── comm/             # UDP receiver + frame decoder
│   ├── backend/          # VehicleData model + warning state machine
│   └── main.cpp          # composition root: wiring, clocks, registration
├── qml/                  # Cluster.Ui module: gauges, telltales, theme
├── tests/                # GTest suites (ctest)
└── .github/workflows/    # build + test on ubuntu-latest
```

## License

MIT — see [LICENSE](LICENSE).
