#pragma once

#include "backend/WarningManager.h"
#include "comm/FrameDecoder.h"

#include <QObject>

namespace cluster::backend {

// The one QML-facing vehicle model. Consumes validated, typed messages from
// the comm layer, owns the HMI-side vocabulary (Q_ENUMs), enforces the
// notification discipline (no redundant emits at 50 Hz frame rates) and runs
// the link watchdog.
//
// Time is always injected as monotonic milliseconds: the composition root
// drives applyMessage()/evaluateLink() from a real clock and a coarse timer,
// the unit tests drive them with literal timestamps. No QTimer in here —
// that is what keeps every state transition testable without an event loop.
class VehicleData : public QObject {
    Q_OBJECT
    Q_PROPERTY(double speedKph READ speedKph NOTIFY speedKphChanged)
    Q_PROPERTY(double rpm READ rpm NOTIFY rpmChanged)
    Q_PROPERTY(Gear gear READ gear NOTIFY gearChanged)
    Q_PROPERTY(DriveMode driveMode READ driveMode NOTIFY driveModeChanged)
    Q_PROPERTY(double fuelPercent READ fuelPercent NOTIFY fuelPercentChanged)
    Q_PROPERTY(double coolantTempC READ coolantTempC NOTIFY coolantTempCChanged)
    Q_PROPERTY(bool signalLost READ signalLost NOTIFY signalLostChanged)
    Q_PROPERTY(WarningManager* warnings READ warnings CONSTANT)

public:
    // HMI vocabulary, deliberately separate from the wire enums in comm:
    // bus encoding and what the UI can express must evolve independently,
    // and the explicit mapping in the .cpp is the only coupling point.
    enum class Gear { Park, Reverse, Neutral, Drive };
    Q_ENUM(Gear)
    enum class DriveMode { Normal, Eco, Sport };
    Q_ENUM(DriveMode)

    // Link is lost after this long without any valid frame (protocol §5).
    static constexpr qint64 kLinkTimeoutMs = 500;

    explicit VehicleData(QObject* parent = nullptr);

    double speedKph() const { return m_speedKph; }
    double rpm() const { return m_rpm; }
    Gear gear() const { return m_gear; }
    DriveMode driveMode() const { return m_driveMode; }
    double fuelPercent() const { return m_fuelPercent; }
    double coolantTempC() const { return m_coolantTempC; }
    bool signalLost() const { return m_signalLost; }
    WarningManager* warnings() const { return m_warnings; }

    // Applies one validated message and refreshes the link watchdog —
    // any catalog frame proves the bus is alive.
    void applyMessage(const comm::Message& message, qint64 nowMs);

    // Periodic staleness check, driven by a coarse timer in the composition
    // root. On timeout: declare signal loss and force motion data to a safe
    // resting state instead of freezing stale values.
    void evaluateLink(qint64 nowMs);

signals:
    void speedKphChanged();
    void rpmChanged();
    void gearChanged();
    void driveModeChanged();
    void fuelPercentChanged();
    void coolantTempCChanged();
    void signalLostChanged();

private:
    void applyPt(const comm::PtStatus& pt);
    void applyBody(const comm::BodyStatus& body);
    void setSpeedKph(double value);
    void setRpm(double value);
    void setSignalLost(bool lost);

    double m_speedKph = 0.0;
    double m_rpm = 0.0;
    Gear m_gear = Gear::Park;
    DriveMode m_driveMode = DriveMode::Normal;
    double m_fuelPercent = 0.0;
    double m_coolantTempC = -40.0; // catalog minimum = "cold / no data yet"
    WarningManager* m_warnings; // owned via QObject parenting
    qint64 m_lastFrameMs = 0;
    bool m_signalLost = true; // boot degraded until the bus proves alive
};

} // namespace cluster::backend
