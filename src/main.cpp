#include "data/clip_repository.h"
#include "service/portal_file_picker.h"
#include "service/render_controller.h"
#include "ui/rounded_image_item.h"
#include "viewmodel/purrmo_viewmodel.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QThreadPool>
#include <QUrl>
#include <QWindow>

namespace {

#ifdef _WIN32
constexpr const char *kInstanceSocketName = "purrmo-windows-single-instance";
#else
constexpr const char *kInstanceSocketName = "purrmo-linux-single-instance";
#endif

QString resolveArgPath(const QString &arg) {
    if (arg.isEmpty()) return {};
    if (arg.startsWith(QStringLiteral("file://"))) {
        return QUrl(arg).toLocalFile();
    }
    return QFileInfo(arg).absoluteFilePath();
}

} // namespace

#ifdef _WIN32
// Prefer the discrete NVIDIA/AMD GPU over integrated graphics on hybrid laptops (Optimus / Switchable Graphics).
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

int main(int argc, char *argv[]) {
#ifdef _WIN32
    // Ensure Qt's QOpenGLContext binds a real Desktop OpenGL 4.3+ ICD driver for GL compute shaders.
    QCoreApplication::setAttribute(Qt::AA_UseDesktopOpenGL);
#endif

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("PurrMo"));
    app.setOrganizationName(QStringLiteral("PurrMo"));
    app.setApplicationDisplayName(QStringLiteral("PurrMo"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));
#ifndef _WIN32
    app.setDesktopFileName(QStringLiteral("purrmo"));
#endif
    app.setWindowIcon(QIcon(QStringLiteral(":/images/ic_purrmo_logo.webp")));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("PurrMo \u2014 Silky GPU Optical-Flow Slow-Motion & High-FPS Video Studio"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption smokeOpt(
        QStringLiteral("smoke-test"),
        QStringLiteral("Load QML/WebP assets and exit cleanly without opening a persistent window."));
    parser.addOption(smokeOpt);
    parser.addPositionalArgument(QStringLiteral("video"), QStringLiteral("Optional video file to open in PurrMo Studio."));
    parser.process(app);

    const bool smokeTest = parser.isSet(smokeOpt);
    const QStringList args = parser.positionalArguments();
    const QString incomingVideo = args.isEmpty() ? QString() : resolveArgPath(args.first());

    // Single-task / single-window behavior matching Android launchMode="singleTask"
    if (!smokeTest) {
        QLocalSocket probe;
        probe.connectToServer(QString::fromLatin1(kInstanceSocketName));
        if (probe.waitForConnected(250)) {
            const QByteArray payload = incomingVideo.isEmpty() ? QByteArray("RAISE\n") : ("OPEN:" + incomingVideo.toUtf8() + "\n");
            probe.write(payload);
            probe.waitForBytesWritten(500);
            probe.disconnectFromServer();
            return 0;
        }
    }

    QLocalServer instanceServer;
    if (!smokeTest) {
        QLocalServer::removeServer(QString::fromLatin1(kInstanceSocketName));
        instanceServer.listen(QString::fromLatin1(kInstanceSocketName));
    }

    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/fredoka.ttf"));
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/quicksand.ttf"));
    QQuickStyle::setStyle(QStringLiteral("Material"));
    qmlRegisterType<purrmo::RoundedImageItem>("PurrMo.UI", 1, 0, "RoundedImageItem");

    purrmo::ClipRepository repository;
    purrmo::RenderController renderController(&repository);
    purrmo::PortalFilePicker filePicker;
    purrmo::PurrMoViewModel viewModel(&repository, &renderController, &filePicker);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("vm"), &viewModel);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    if (smokeTest) {
        const bool webpOk = !QImage(QStringLiteral(":/images/img_purrmo_hero_cat.webp")).isNull();
        // Pump events briefly so background hardware probing (which marshals GL checks onto the GUI thread) can finish cleanly.
        QElapsedTimer drainTimer;
        drainTimer.start();
        while (QThreadPool::globalInstance()->activeThreadCount() > 0 && drainTimer.elapsed() < 5000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
        QThreadPool::globalInstance()->waitForDone(2000);
        return webpOk ? 0 : 2;
    }

    QObject::connect(&instanceServer, &QLocalServer::newConnection, &app, [&]() {
        while (auto *sock = instanceServer.nextPendingConnection()) {
            QObject::connect(sock, &QLocalSocket::readyRead, &app, [&, sock]() {
                const QByteArray msg = sock->readAll().trimmed();
                if (msg.startsWith("OPEN:")) {
                    const QString path = QString::fromUtf8(msg.mid(5));
                    viewModel.loadVideoFromPathOrUrl(path, true);
                }
                if (!engine.rootObjects().isEmpty()) {
                    if (auto *win = qobject_cast<QWindow *>(engine.rootObjects().first())) {
                        win->show();
                        win->raise();
                        win->requestActivate();
                    }
                }
                sock->disconnectFromServer();
                sock->deleteLater();
            });
        }
    });

    if (!incomingVideo.isEmpty()) {
        viewModel.loadVideoFromPathOrUrl(incomingVideo, true);
    }

    return app.exec();
}
