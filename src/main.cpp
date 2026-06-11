#include "backend/VehicleData.h"
#include "backend/WarningManager.h"
#include "comm/UdpReceiver.h"

#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlEngine>
#include <QTimer>
#include <QUrl>

#include <cstdlib>

using cluster::backend::VehicleData;
using cluster::comm::UdpReceiver;

namespace {
constexpr quint16 kDefaultPort = 18888;
// One heartbeat drives every time-based evaluation (watchdog, debounce,
// blink). The decisions compare injected timestamps, so this only sets the
// granularity; Precise type so the 350 ms flash cadence (7 ticks) does not
// wander with the coarse-timer 5% slack.
constexpr int kTickPeriodMs = 50;
} // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("instrument-cluster"));
    QGuiApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Qt 6 instrument cluster fed by CAN-style frames over UDP"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption portOption({QStringLiteral("p"), QStringLiteral("port")},
                                        QStringLiteral("UDP port to listen on."),
                                        QStringLiteral("port"), QString::number(kDefaultPort));
    parser.addOption(portOption);
    parser.process(app);

    bool portOk = false;
    const quint16 port = parser.value(portOption).toUShort(&portOk);
    if (!portOk)
        parser.showHelp(EXIT_FAILURE);

    // Composition root: every cross-layer connection and every real clock
    // lives here, which is exactly what keeps the layers testable alone.
    VehicleData vehicleData;
    UdpReceiver receiver;

    QElapsedTimer clock; // monotonic — wall clock jumps must never fake a timeout
    clock.start();

    QObject::connect(&receiver, &UdpReceiver::messageReceived, &vehicleData,
                     [&vehicleData, &clock](const cluster::comm::Message& message) {
                         vehicleData.applyMessage(message, clock.elapsed());
                     });

    QTimer tickTimer;
    tickTimer.setInterval(kTickPeriodMs);
    tickTimer.setTimerType(Qt::PreciseTimer);
    QObject::connect(&tickTimer, &QTimer::timeout, &vehicleData, [&vehicleData, &clock] {
        const qint64 now = clock.elapsed();
        vehicleData.evaluateLink(now);
        vehicleData.warnings()->evaluate(now);
    });
    tickTimer.start();

    if (!receiver.bind(port)) {
        qCritical("Cannot bind UDP port %u — is another cluster instance running?",
                  static_cast<unsigned>(port));
        return EXIT_FAILURE;
    }

    // Singleton *instance* registration: the model must be constructed and
    // wired up here before QML sees it, which rules out letting QML create
    // it (plain qmlRegisterType). Compared to setContextProperty this is
    // typed, importable and visible to tooling instead of a stringly-typed
    // global. The app owns the object; QML only observes it.
    qmlRegisterSingletonInstance("Cluster.Backend", 1, 0, "VehicleData", &vehicleData);
    // Uncreatable: QML needs the type only for its enums (WarningManager.X)
    // and typed property access; the one instance hangs off VehicleData.
    qmlRegisterUncreatableType<cluster::backend::WarningManager>(
        "Cluster.Backend", 1, 0, "WarningManager",
        QStringLiteral("Owned by VehicleData; access it via VehicleData.warnings"));

    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt/qml")); // default from 6.5; 6.4 needs it
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(EXIT_FAILURE); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Cluster/Ui/Main.qml")));

    return app.exec();
}
