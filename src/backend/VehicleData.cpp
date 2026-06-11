#include "backend/VehicleData.h"

#include <variant>

namespace cluster::backend {
namespace {

template <class... Ts> struct Overloaded : Ts... { using Ts::operator()...; };
template <class... Ts> Overloaded(Ts...) -> Overloaded<Ts...>;

VehicleData::Gear toHmiGear(comm::Gear gear) {
    switch (gear) {
    case comm::Gear::Park:
        return VehicleData::Gear::Park;
    case comm::Gear::Reverse:
        return VehicleData::Gear::Reverse;
    case comm::Gear::Neutral:
        return VehicleData::Gear::Neutral;
    case comm::Gear::Drive:
        return VehicleData::Gear::Drive;
    }
    Q_UNREACHABLE(); // decoder admits only the four catalog encodings
}

VehicleData::DriveMode toHmiDriveMode(comm::DriveMode mode) {
    switch (mode) {
    case comm::DriveMode::Normal:
        return VehicleData::DriveMode::Normal;
    case comm::DriveMode::Eco:
        return VehicleData::DriveMode::Eco;
    case comm::DriveMode::Sport:
        return VehicleData::DriveMode::Sport;
    }
    Q_UNREACHABLE();
}

} // namespace

VehicleData::VehicleData(QObject* parent) : QObject(parent) {}

void VehicleData::applyMessage(const comm::Message& message, qint64 nowMs) {
    std::visit(Overloaded{
                   [this](const comm::PtStatus& pt) { applyPt(pt); },
                   [this](const comm::BodyStatus& body) { applyBody(body); },
                   [](const comm::IndStatus&) {
                       // Lamp and indicator content feeds the warning state
                       // machine, which lands with the telltale stage; the
                       // frame still refreshes the link below.
                   },
               },
               message);

    m_lastFrameMs = nowMs;
    setSignalLost(false);
}

void VehicleData::evaluateLink(qint64 nowMs) {
    if (!m_signalLost && nowMs - m_lastFrameMs >= kLinkTimeoutMs)
        setSignalLost(true);
}

void VehicleData::applyPt(const comm::PtStatus& pt) {
    setSpeedKph(pt.speedKph);
    setRpm(pt.rpm);
    // Per-signal validity (protocol §3): an undefined gear or drive mode
    // keeps the last valid value while the rest of the frame applies.
    if (pt.gear) {
        const Gear gear = toHmiGear(*pt.gear);
        if (gear != m_gear) {
            m_gear = gear;
            emit gearChanged();
        }
    }
    if (pt.driveMode) {
        const DriveMode mode = toHmiDriveMode(*pt.driveMode);
        if (mode != m_driveMode) {
            m_driveMode = mode;
            emit driveModeChanged();
        }
    }
}

void VehicleData::applyBody(const comm::BodyStatus& body) {
    // Exact double comparison is the correct dedup here: equal raw frames
    // produce bit-identical doubles through the decoder's integer math.
    if (body.fuelPercent != m_fuelPercent) {
        m_fuelPercent = body.fuelPercent;
        emit fuelPercentChanged();
    }
    if (body.coolantTempC != m_coolantTempC) {
        m_coolantTempC = body.coolantTempC;
        emit coolantTempCChanged();
    }
}

void VehicleData::setSpeedKph(double value) {
    if (value != m_speedKph) {
        m_speedKph = value;
        emit speedKphChanged();
    }
}

void VehicleData::setRpm(double value) {
    if (value != m_rpm) {
        m_rpm = value;
        emit rpmChanged();
    }
}

void VehicleData::setSignalLost(bool lost) {
    if (lost == m_signalLost)
        return;
    if (lost) {
        // Safe state on loss (protocol §5): motion data must not freeze at
        // its last live value, so the needles fall to rest. Slow-moving
        // body values stay; the UI communicates degradation as a whole.
        setSpeedKph(0.0);
        setRpm(0.0);
    }
    m_signalLost = lost;
    emit signalLostChanged();
}

} // namespace cluster::backend
