#include "data/clip_repository.h"
#include "engine/slowmo_video_processor.h"
#include "service/portal_file_picker.h"
#include "service/render_controller.h"
#include "ui/rounded_image_item.h"
#include "viewmodel/purrmo_viewmodel.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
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
#include <QTemporaryDir>
#include <QThreadPool>
#include <QUrl>
#include <QWindow>
#include <atomic>
#include <cstdio>

extern "C" {
#include <libavformat/avformat.h>
}

#ifndef PURRMO_HAS_CUDA
#define PURRMO_HAS_CUDA 0
#endif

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

#if defined(_WIN32) && !PURRMO_HAS_CUDA
// Prefer the discrete GPU for OpenGL Compute fallback when CUDA is not built in.
// On CUDA builds, keep Qt Quick D3D11 UI on the display iGPU so GTX/RTX 3D queues never contend with Optimus DXGI copies.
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
    const QCommandLineOption benchOpt(
        QStringLiteral("bench"),
        QStringLiteral("Run a headless 240fps Silky benchmark on the given video and print stage + NVML metrics."));
    parser.addOption(benchOpt);
    parser.addPositionalArgument(QStringLiteral("video"), QStringLiteral("Optional video file to open in PurrMo Studio."));
    parser.process(app);

    const bool smokeTest = parser.isSet(smokeOpt);
    const bool benchMode = parser.isSet(benchOpt);
    const QStringList args = parser.positionalArguments();
    const QString incomingVideo = args.isEmpty() ? QString() : resolveArgPath(args.first());

    if (benchMode) {
#ifdef _WIN32
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (!hOut || hOut == INVALID_HANDLE_VALUE || GetFileType(hOut) == FILE_TYPE_UNKNOWN) {
            if (AttachConsole(ATTACH_PARENT_PROCESS)) {
                FILE *fOut = nullptr;
                FILE *fErr = nullptr;
                freopen_s(&fOut, "CONOUT$", "w", stdout);
                freopen_s(&fErr, "CONOUT$", "w", stderr);
            }
        }
#endif
        if (incomingVideo.isEmpty() || !QFileInfo::exists(incomingVideo)) {
            std::fprintf(stderr, "Usage: PurrMo --bench <video_path>\n");
            return 2;
        }
        qint64 durationMs = 15000;
        AVFormatContext *fmt = nullptr;
        if (avformat_open_input(&fmt, incomingVideo.toUtf8().constData(), nullptr, nullptr) >= 0) {
            if (avformat_find_stream_info(fmt, nullptr) >= 0 && fmt->duration > 0) {
                durationMs = std::max<qint64>(500, (fmt->duration * 1000LL) / AV_TIME_BASE);
            }
            avformat_close_input(&fmt);
        }
        QTemporaryDir benchTemp;
        purrmo::ProcessVideoRequest req;
        req.inputPath = incomingVideo;
        req.outputFilePath = benchTemp.filePath(QStringLiteral("bench_out.mp4"));
        req.thumbnailFilePath = benchTemp.filePath(QStringLiteral("bench_thumb.webp"));
        req.tempDir = benchTemp.path();
        req.trimStartMs = (durationMs > 45000) ? 15000 : 0;
        req.trimEndMs = std::min<qint64>(durationMs, req.trimStartMs + 15000);
        req.speedPreset = purrmo::SpeedPreset::NormalBoost;
        req.smoothnessPreset = purrmo::SmoothnessPreset::Silky;
        req.outputQuality = purrmo::OutputQualityPreset::Original;
        req.targetFpsPreset = purrmo::TargetFpsPreset::Fps240;
        req.muteAudio = true;

        std::atomic<bool> cancelled{false};
        QString err;
        const auto res = purrmo::SlowMoVideoProcessor::processVideo(req, cancelled, nullptr, &err);
        if (res.totalOutputFrames <= 0) {
            std::fprintf(stderr, "BENCH FAILED: %s\n", err.toUtf8().constData());
            return 3;
        }
        std::printf("BENCH OK: %s\n", res.perfSummary.toUtf8().constData());
        return 0;
    }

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
