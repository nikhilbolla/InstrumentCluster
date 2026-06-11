#pragma once

#include "comm/FrameDecoder.h"

#include <QObject>

#include <array>

namespace cluster::backend {

// State machine for warning lamps and indicators.
//
// Each warning runs Off -> Pending -> Active: a flag must persist for the
// debounce on-delay before its lamp lights (a flickering sender must never
// flicker a telltale), while clearing is immediate. The active set is
// arbitrated into one `primary` warning for the banner slot; the telltale
// strip shows all active lamps.
//
// Turn indicators carry *commanded* state on the bus (BCM-style) and the
// cluster generates the flash cadence: phase starts ON at the engage edge,
// and a second indicator joining (hazard) inherits the running rhythm like
// lamps on a shared flasher relay.
//
// Same testability contract as VehicleData: update()/evaluate() take
// injected monotonic milliseconds, no timers in here.
class WarningManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool seatbelt READ seatbelt NOTIFY seatbeltChanged)
    Q_PROPERTY(bool checkEngine READ checkEngine NOTIFY checkEngineChanged)
    Q_PROPERTY(bool battery READ battery NOTIFY batteryChanged)
    Q_PROPERTY(bool lowFuel READ lowFuel NOTIFY lowFuelChanged)
    Q_PROPERTY(Warning primary READ primary NOTIFY primaryChanged)
    Q_PROPERTY(bool leftIndicatorLit READ leftIndicatorLit NOTIFY leftIndicatorLitChanged)
    Q_PROPERTY(bool rightIndicatorLit READ rightIndicatorLit NOTIFY rightIndicatorLitChanged)
    Q_PROPERTY(bool highBeamOn READ highBeamOn NOTIFY highBeamOnChanged)

public:
    enum class Warning { None, Seatbelt, Battery, CheckEngine, LowFuel };
    Q_ENUM(Warning)

    // A flag must persist this long before its lamp lights; clearing is
    // immediate.
    static constexpr qint64 kDebounceMs = 150;
    // 350 ms half-period = 86 flashes/min, inside UNECE R48's 90 +/- 30,
    // and a multiple of the composition root's 50 ms tick so the cadence
    // lands exactly on the evaluation grid.
    static constexpr qint64 kBlinkHalfPeriodMs = 350;

    explicit WarningManager(QObject* parent = nullptr);

    bool seatbelt() const { return lampActive(Warning::Seatbelt); }
    bool checkEngine() const { return lampActive(Warning::CheckEngine); }
    bool battery() const { return lampActive(Warning::Battery); }
    bool lowFuel() const { return lampActive(Warning::LowFuel); }
    Warning primary() const { return m_primary; }
    bool leftIndicatorLit() const { return m_leftLit; }
    bool rightIndicatorLit() const { return m_rightLit; }
    bool highBeamOn() const { return m_highBeam; }

    // Feed one IND_STATUS frame. Flag edges are timestamped here; immediate
    // effects (lamp clear, indicator engage) apply in the same call.
    void update(const comm::IndStatus& ind, qint64 nowMs);

    // Time-driven re-evaluation: debounce expiries and blink phase. Driven
    // by the composition root's tick between frames.
    void evaluate(qint64 nowMs);

    // Signal-lost safe state (protocol §5): no stale lamp may look alive.
    void clearAll();

signals:
    void seatbeltChanged();
    void checkEngineChanged();
    void batteryChanged();
    void lowFuelChanged();
    void primaryChanged();
    void leftIndicatorLitChanged();
    void rightIndicatorLitChanged();
    void highBeamOnChanged();

private:
    struct LampState {
        bool commanded = false; // raw flag from the bus
        qint64 commandedSinceMs = 0;
        bool active = false; // post-debounce; what the UI shows
    };

    // One row per warning; adding a lamp is one line here plus a property.
    struct Channel {
        Warning id;
        void (WarningManager::*notify)();
        bool comm::IndStatus::*flag;
        LampState state;
    };

    bool lampActive(Warning id) const;
    void refreshPrimary();
    void applyIndicatorOutputs(bool left, bool right);

    // Array order IS the arbitration priority, highest first.
    std::array<Channel, 4> m_channels{{
        {Warning::Seatbelt, &WarningManager::seatbeltChanged, &comm::IndStatus::seatbelt, {}},
        {Warning::Battery, &WarningManager::batteryChanged, &comm::IndStatus::battery, {}},
        {Warning::CheckEngine, &WarningManager::checkEngineChanged, &comm::IndStatus::checkEngine,
         {}},
        {Warning::LowFuel, &WarningManager::lowFuelChanged, &comm::IndStatus::lowFuel, {}},
    }};

    bool m_turnLeftCommanded = false;
    bool m_turnRightCommanded = false;
    qint64 m_blinkEpochMs = 0;
    bool m_leftLit = false;
    bool m_rightLit = false;
    bool m_highBeam = false;
    Warning m_primary = Warning::None;
};

} // namespace cluster::backend
