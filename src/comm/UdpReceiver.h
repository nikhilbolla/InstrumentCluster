#pragma once

#include "comm/FrameDecoder.h"

#include <QObject>
#include <QUdpSocket>

namespace cluster::comm {

// Transport adapter: owns the UDP socket, feeds every datagram through the
// frame decoder and emits fully validated, typed messages. All protocol
// knowledge lives in FrameDecoder; this class only moves bytes and counts.
//
// Deliberately event-driven (readyRead) on the GUI thread: at the catalog's
// aggregate rate (~70 frames/s) decode cost is microseconds, far below the
// point where a dedicated Rx thread would pay for its queueing complexity.
class UdpReceiver : public QObject {
    Q_OBJECT
public:
    explicit UdpReceiver(QObject* parent = nullptr);

    // Binds to loopback only: the simulator runs on the same host and nothing
    // else is supposed to feed the cluster. Port 0 picks an ephemeral port.
    [[nodiscard]] bool bind(quint16 port);
    quint16 boundPort() const;

    // Diagnostics; also used by the unit tests to observe invalid traffic.
    quint64 acceptedCount() const { return m_accepted; }
    quint64 ignoredCount() const { return m_ignored; } // unknown catalog IDs
    quint64 rejectedCount() const { return m_rejected; } // malformed datagrams

signals:
    void messageReceived(const Message& message);

private:
    void onReadyRead();

    QUdpSocket m_socket;
    quint64 m_accepted = 0;
    quint64 m_ignored = 0;
    quint64 m_rejected = 0;
};

} // namespace cluster::comm
