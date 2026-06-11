#include "comm/UdpReceiver.h"

#include <QTest>
#include <QUdpSocket>

#include <gtest/gtest.h>

#include <optional>

using namespace cluster::comm;

namespace {

// The worked example from docs/protocol.md §7.
QByteArray ptDatagram() {
    return QByteArray::fromHex("0100082292271003020000");
}

} // namespace

TEST(UdpReceiver, EmitsTypedMessageForValidDatagram) {
    UdpReceiver receiver;
    ASSERT_TRUE(receiver.bind(0)); // ephemeral port: parallel test runs never collide

    std::optional<Message> received;
    QObject::connect(&receiver, &UdpReceiver::messageReceived,
                     [&received](const Message& m) { received = m; });

    QUdpSocket sender;
    sender.writeDatagram(ptDatagram(), QHostAddress::LocalHost, receiver.boundPort());

    ASSERT_TRUE(QTest::qWaitFor([&received] { return received.has_value(); }, 1000));
    ASSERT_TRUE(std::holds_alternative<PtStatus>(*received));
    EXPECT_DOUBLE_EQ(std::get<PtStatus>(*received).speedKph, 88.5);
    EXPECT_EQ(receiver.acceptedCount(), 1u);
    EXPECT_EQ(receiver.rejectedCount(), 0u);
}

TEST(UdpReceiver, CountsMalformedDatagramWithoutEmitting) {
    UdpReceiver receiver;
    ASSERT_TRUE(receiver.bind(0));

    int emissions = 0;
    QObject::connect(&receiver, &UdpReceiver::messageReceived,
                     [&emissions](const Message&) { ++emissions; });

    QUdpSocket sender;
    sender.writeDatagram(QByteArrayLiteral("junk"), QHostAddress::LocalHost,
                         receiver.boundPort());

    ASSERT_TRUE(QTest::qWaitFor([&receiver] { return receiver.rejectedCount() == 1; }, 1000));
    EXPECT_EQ(emissions, 0);
    EXPECT_EQ(receiver.acceptedCount(), 0u);
}

TEST(UdpReceiver, CountsForeignIdAsIgnoredTraffic) {
    UdpReceiver receiver;
    ASSERT_TRUE(receiver.bind(0));

    int emissions = 0;
    QObject::connect(&receiver, &UdpReceiver::messageReceived,
                     [&emissions](const Message&) { ++emissions; });

    // Well-formed frame with an ID outside our Rx catalog (0x123, DLC 8).
    QUdpSocket sender;
    sender.writeDatagram(QByteArray::fromHex("0123080000000000000000"), QHostAddress::LocalHost,
                         receiver.boundPort());

    ASSERT_TRUE(QTest::qWaitFor([&receiver] { return receiver.ignoredCount() == 1; }, 1000));
    EXPECT_EQ(emissions, 0);
    EXPECT_EQ(receiver.rejectedCount(), 0u);
}
