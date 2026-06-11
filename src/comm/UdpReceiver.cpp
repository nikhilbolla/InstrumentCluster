#include "comm/UdpReceiver.h"

#include <QNetworkDatagram>

namespace cluster::comm {

UdpReceiver::UdpReceiver(QObject* parent) : QObject(parent) {
    connect(&m_socket, &QUdpSocket::readyRead, this, &UdpReceiver::onReadyRead);
}

bool UdpReceiver::bind(quint16 port) {
    return m_socket.bind(QHostAddress::LocalHost, port);
}

quint16 UdpReceiver::boundPort() const {
    return m_socket.localPort();
}

void UdpReceiver::onReadyRead() {
    while (m_socket.hasPendingDatagrams()) {
        const QByteArray payload = m_socket.receiveDatagram().data();
        const DecodeResult result =
            decodeDatagram(reinterpret_cast<const std::uint8_t*>(payload.constData()),
                           static_cast<std::size_t>(payload.size()));

        switch (result.status) {
        case DecodeStatus::Ok:
            ++m_accepted;
            emit messageReceived(*result.message);
            break;
        case DecodeStatus::UnknownId:
            // Foreign-but-well-formed traffic is normal on a shared bus;
            // count it for diagnostics but raise no error.
            ++m_ignored;
            break;
        default:
            ++m_rejected;
            break;
        }
    }
}

} // namespace cluster::comm
