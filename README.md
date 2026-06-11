# Instrument Cluster Simulator

A digital car instrument cluster for desktop Linux — Qt 6 / QML in front, a
C++17 backend behind it, fed by a Python vehicle simulator through a CAN-style
UDP protocol. Built to mirror how a production HMI ↔ ECU pipeline is layered.

**Status: under construction.** Comm layer, backend, UI, simulator and CI land
as separate commits; the full README (architecture, screenshots, build guide)
comes last.

## License

MIT — see [LICENSE](LICENSE).
