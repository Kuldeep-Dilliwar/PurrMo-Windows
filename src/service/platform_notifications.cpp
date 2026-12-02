#include "platform_notifications.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaObject>
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <QTimer>
#elif PURRMO_HAS_DBUS
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QVariantMap>
#endif

namespace purrmo {

namespace {

QString formatDurMs(qint64 ms) {
    const qint64 tenthsTotal = std::max<qint64>(0, ms) / 100;
    const qint64 secs = tenthsTotal / 10;
    const qint64 tenths = tenthsTotal % 10;
    if (secs >= 60) {
        return QStringLiteral("%1:%2.%3")
            .arg(secs / 60)
            .arg(secs % 60, 2, 10, QLatin1Char('0'))
            .arg(tenths);
    }
    return QStringLiteral("%1.%2s").arg(secs).arg(tenths);
}

#ifdef _WIN32
void copyWideTruncated(wchar_t *dst, size_t dstChars, const QString &src) {
    if (!dst || dstChars == 0) return;
    const std::wstring w = src.toStdWString();
    const size_t n = std::min(dstChars - 1, w.size());
    std::copy_n(w.data(), n, dst);
    dst[n] = L'\0';
}

struct WinTrayNotifier {
    HWND hwnd = nullptr;
    bool iconAdded = false;
    QTimer *hideTimer = nullptr;

    static WinTrayNotifier &instance() {
        static WinTrayNotifier s;
        return s;
    }

    void ensureInitialized(QGuiApplication *app) {
        if (hwnd) return;
        hwnd = CreateWindowExW(
            0, L"STATIC", L"PurrMoTrayNotify", 0,
            0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!hwnd) return;

        hideTimer = new QTimer(app);
        hideTimer->setSingleShot(true);
        hideTimer->setInterval(15000);
        QObject::connect(hideTimer, &QTimer::timeout, app, [this]() { cleanupIcon(); });
        QObject::connect(app, &QCoreApplication::aboutToQuit, app, [this]() { shutdown(); });
    }

    void showBalloon(const QString &title, const QString &body, bool isError) {
        auto *guiApp = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
        if (!guiApp || guiApp->platformName() == QStringLiteral("offscreen")) return;

        ensureInitialized(guiApp);
        if (!hwnd) return;

        NOTIFYICONDATAW nid{};
        nid.cbSize = sizeof(nid);
        nid.hWnd = hwnd;
        nid.uID = 1001;

        if (!iconAdded) {
            nid.uFlags = NIF_ICON | NIF_TIP;
            HICON appIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101));
            nid.hIcon = appIcon ? appIcon : LoadIconW(nullptr, IDI_APPLICATION);
            copyWideTruncated(nid.szTip, sizeof(nid.szTip) / sizeof(wchar_t), QStringLiteral("PurrMo"));
            if (!Shell_NotifyIconW(NIM_ADD, &nid)) return;
            iconAdded = true;
        }

        nid.uFlags = NIF_INFO;
        nid.dwInfoFlags = (isError ? NIIF_ERROR : NIIF_INFO) | NIIF_RESPECT_QUIET_TIME;
        copyWideTruncated(nid.szInfoTitle, sizeof(nid.szInfoTitle) / sizeof(wchar_t), title);
        copyWideTruncated(nid.szInfo, sizeof(nid.szInfo) / sizeof(wchar_t), body);
        Shell_NotifyIconW(NIM_MODIFY, &nid);

        if (hideTimer) hideTimer->start();
    }

    void cleanupIcon() {
        if (!hwnd || !iconAdded) return;
        NOTIFYICONDATAW nid{};
        nid.cbSize = sizeof(nid);
        nid.hWnd = hwnd;
        nid.uID = 1001;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        iconAdded = false;
    }

    void shutdown() {
        cleanupIcon();
        if (hwnd) {
            DestroyWindow(hwnd);
            hwnd = nullptr;
        }
        hideTimer = nullptr;
    }
};
#endif

} // namespace

void PlatformNotifications::sendNotify(
    const QString &summary,
    const QString &body,
    const QString &iconPath,
    int urgency,
    uint replacesId) {
#ifdef _WIN32
    Q_UNUSED(iconPath);
    Q_UNUSED(replacesId);
    auto *guiApp = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (!guiApp || guiApp->platformName() == QStringLiteral("offscreen")) return;

    const bool isError = (urgency >= 2);
    QMetaObject::invokeMethod(
        guiApp,
        [summary, body, isError]() {
            WinTrayNotifier::instance().showBalloon(summary, body, isError);
        },
        Qt::QueuedConnection);
#elif PURRMO_HAS_DBUS
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("Notify"));

    QVariantMap hints;
    hints.insert(QStringLiteral("urgency"), static_cast<uchar>(urgency));
    hints.insert(QStringLiteral("desktop-entry"), QStringLiteral("purrmo"));

    const QString appIcon = (!iconPath.isEmpty() && QFileInfo::exists(iconPath))
                                ? iconPath
                                : QStringLiteral("purrmo");

    msg << QStringLiteral("PurrMo")
        << replacesId
        << appIcon
        << summary
        << body
        << QStringList{}
        << hints
        << 6000;

    QDBusConnection::sessionBus().asyncCall(msg);
#else
    Q_UNUSED(summary);
    Q_UNUSED(body);
    Q_UNUSED(iconPath);
    Q_UNUSED(urgency);
    Q_UNUSED(replacesId);
#endif
}

void PlatformNotifications::postCompletionNotification(const SlowMoClip &clip, int remainingInQueue) {
    const SpeedPreset sp = speedPresetFromFactor(clip.speedFactor);
    const auto spInfo = speedPresetInfo(sp);
    const QString durLabel = formatDurMs(clip.outputDurationMs);
    const QString queueNote = (remainingInQueue > 0)
                                  ? QStringLiteral(" (%1 more weaving in queue\u2026)").arg(remainingInQueue)
                                  : QString();

    const QString body = spInfo.isFpsBoostOnly
                             ? QStringLiteral("\"%1\" is now boosted to silky %2 fps (%3)!%4")
                                   .arg(clip.title)
                                   .arg(clip.fps)
                                   .arg(durLabel, queueNote)
                             : QStringLiteral("\"%1\" is now %2 of silky %3 (%4 fps) slow motion!%5")
                                   .arg(clip.title, durLabel, spInfo.label)
                                   .arg(clip.fps)
                                   .arg(queueNote);

    sendNotify(
        QStringLiteral("Meow! Your PurrMo is purr-fectly ready!"),
        body,
        clip.thumbnailPath,
        1);
}

void PlatformNotifications::postBatchAllDoneNotification(const std::vector<SlowMoClip> &completedClips) {
    if (completedClips.size() < 2) return;
    QStringList lines;
    lines.reserve(6);
    lines.append(QStringLiteral("All %1 silky slow-mo videos are saved in My Clips!").arg(completedClips.size()));
    const int limit = std::min<int>(static_cast<int>(completedClips.size()), 4);
    for (int i = 0; i < limit; ++i) {
        lines.append(QStringLiteral("\u2022 %1 \u00B7 %2")
                         .arg(completedClips[i].title, formatDurMs(completedClips[i].outputDurationMs)));
    }
    if (completedClips.size() > 4) {
        lines.append(QStringLiteral("+ %1 more silky clips").arg(completedClips.size() - 4));
    }

    sendNotify(
        QStringLiteral("Purr-fect batch! All %1 PurrMos are ready!").arg(completedClips.size()),
        lines.join(QLatin1Char('\n')),
        completedClips.front().thumbnailPath,
        1,
        1002);
}

void PlatformNotifications::postErrorNotification(const QString &clipTitle, const QString &errorMessage) {
    sendNotify(
        QStringLiteral("Aww, PurrMo hit a little hairball"),
        QStringLiteral("\"%1\": %2").arg(clipTitle, errorMessage),
        QString(),
        2,
        1003);
}

} // namespace purrmo
