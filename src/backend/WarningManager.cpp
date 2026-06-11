#include "backend/WarningManager.h"

namespace cluster::backend {

WarningManager::WarningManager(QObject* parent) : QObject(parent) {}

bool WarningManager::lampActive(Warning id) const {
    for (const Channel& ch : m_channels) {
        if (ch.id == id)
            return ch.state.active;
    }
    return false;
}

void WarningManager::update(const comm::IndStatus& ind, qint64 nowMs) {
    for (Channel& ch : m_channels) {
        const bool flag = ind.*ch.flag;
        if (flag && !ch.state.commanded) {
            ch.state.commanded = true;
            ch.state.commandedSinceMs = nowMs; // (re)start the on-delay
        } else if (!flag && ch.state.commanded) {
            ch.state.commanded = false;
            if (ch.state.active) {
                // Clearing is immediate: a resolved fault must vanish at
                // once, only the *onset* is debounced.
                ch.state.active = false;
                emit(this->*ch.notify)();
            }
        }
    }

    const bool anyTurnBefore = m_turnLeftCommanded || m_turnRightCommanded;
    m_turnLeftCommanded = ind.turnLeft;
    m_turnRightCommanded = ind.turnRight;
    if ((m_turnLeftCommanded || m_turnRightCommanded) && !anyTurnBefore) {
        // Engage edge: lamp goes ON immediately. A second indicator joining
        // later (hazard) deliberately does NOT reset the epoch — it joins
        // the running rhythm, like lamps on a shared flasher relay.
        m_blinkEpochMs = nowMs;
    }

    if (m_highBeam != ind.highBeam) {
        m_highBeam = ind.highBeam;
        emit highBeamOnChanged();
    }

    evaluate(nowMs);
}

void WarningManager::evaluate(qint64 nowMs) {
    for (Channel& ch : m_channels) {
        if (ch.state.commanded && !ch.state.active &&
            nowMs - ch.state.commandedSinceMs >= kDebounceMs) {
            ch.state.active = true;
            emit(this->*ch.notify)();
        }
    }
    refreshPrimary();

    // Blink phase counts half-periods since the engage edge; even = ON, so
    // the lamp is lit the moment the stalk engages.
    const bool phaseOn = (nowMs - m_blinkEpochMs) / kBlinkHalfPeriodMs % 2 == 0;
    applyIndicatorOutputs(m_turnLeftCommanded && phaseOn, m_turnRightCommanded && phaseOn);
}

void WarningManager::clearAll() {
    for (Channel& ch : m_channels) {
        ch.state.commanded = false;
        if (ch.state.active) {
            ch.state.active = false;
            emit(this->*ch.notify)();
        }
    }
    m_turnLeftCommanded = false;
    m_turnRightCommanded = false;
    if (m_highBeam) {
        m_highBeam = false;
        emit highBeamOnChanged();
    }
    applyIndicatorOutputs(false, false);
    refreshPrimary();
}

void WarningManager::refreshPrimary() {
    Warning next = Warning::None;
    for (const Channel& ch : m_channels) {
        if (ch.state.active) {
            next = ch.id; // first hit wins: array order is priority
            break;
        }
    }
    if (next != m_primary) {
        m_primary = next;
        emit primaryChanged();
    }
}

void WarningManager::applyIndicatorOutputs(bool left, bool right) {
    if (left != m_leftLit) {
        m_leftLit = left;
        emit leftIndicatorLitChanged();
    }
    if (right != m_rightLit) {
        m_rightLit = right;
        emit rightIndicatorLitChanged();
    }
}

} // namespace cluster::backend
