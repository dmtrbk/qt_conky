#include "deskmodel.h"
#include "x11desktop.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QTextStream>
#include <QTimer>

#include <unistd.h>

namespace {

QScreen *laptopScreen()
{
    const auto screens = QGuiApplication::screens();
    for (QScreen *screen : screens) {
        const QString name = screen->name().toLower();
        if (name.contains(QLatin1String("lvds")) || name.contains(QLatin1String("edp"))
            || name.contains(QLatin1String("laptop")))
            return screen;
    }
    return QGuiApplication::primaryScreen();
}

void placeOnDesktop(QQuickWindow *window)
{
    static bool busy = false;
    if (busy)
        return;
    busy = true;
    QScreen *screen = laptopScreen();
    if (screen) {
        const QRect screenRect = screen->geometry();
        const QRect geometry(screenRect.x(), screenRect.y(), screenRect.width(),
                             qMax(1, screenRect.height() - 1));
        window->setGeometry(geometry);
        moveX11Window(window, geometry);
    }
    busy = false;
}

} // namespace

int main(int argc, char *argv[])
{
    QStringList earlyArgs;
    for (int i = 1; i < argc; ++i)
        earlyArgs << QString::fromLocal8Bit(argv[i]);
    const bool forceWayland = earlyArgs.contains(QStringLiteral("--wayland"));
    const bool forceX11 = earlyArgs.contains(QStringLiteral("--x11"));
    const QByteArray desktop = qgetenv("XDG_CURRENT_DESKTOP").toLower();
    const bool gnome = desktop.contains("gnome");
    const bool waylandSession = qgetenv("XDG_SESSION_TYPE") == "wayland" || !qgetenv("WAYLAND_DISPLAY").isEmpty();
    if (forceX11 || (!forceWayland && gnome && waylandSession && !qgetenv("DISPLAY").isEmpty()))
        qputenv("QT_QPA_PLATFORM", "xcb");

    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("qt_conky"));
    QCoreApplication::setOrganizationName(QStringLiteral("qt_conky"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("qt_widjet"));
    QGuiApplication::setDesktopFileName(QStringLiteral("qt_widjet"));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({QStringLiteral("settings"), QStringLiteral("Открыть выбор города и почты")});
    parser.addOption({QStringLiteral("x11"), QStringLiteral("Рисовать через XWayland/X11")});
    parser.addOption({QStringLiteral("wayland"), QStringLiteral("Остаться нативным Wayland-клиентом")});
    parser.addOption({QStringLiteral("desktop-type"),
                      QStringLiteral("Просить _NET_WM_WINDOW_TYPE_DESKTOP (на GNOME окно обычно не видно)")});
    parser.addOption({QStringLiteral("check"), QStringLiteral("Напечатать погоду и почту и выйти")});
    parser.addOption({QStringLiteral("screenshot"), QStringLiteral("Сохранить снимок окна и выйти"), QStringLiteral("file")});
    parser.process(app);

    const bool toolMode = parser.isSet(QStringLiteral("check")) || parser.isSet(QStringLiteral("screenshot"));
    const QString serverName = QStringLiteral("qt_conky-%1").arg(getuid());
    if (!toolMode) {
        QLocalSocket socket;
        socket.connectToServer(serverName);
        if (socket.waitForConnected(200)) {
            socket.write(parser.isSet(QStringLiteral("settings")) ? "settings\n" : "settings\n");
            socket.flush();
            socket.waitForBytesWritten(200);
            return 0;
        }
    }

    const QString platform = QGuiApplication::platformName();
    const QString platformNote = platform == QLatin1String("xcb")
        ? QStringLiteral("X11: окно ниже обычных (_NET_WM_STATE_BELOW, sticky, без панели задач). "
                         "На GNOME тип _NET_WM_WINDOW_TYPE_DESKTOP не ставится — оболочка такое окно не показывает. "
                         "Флаг --desktop-type включает его для других оконных менеджеров.")
        : QStringLiteral("Wayland: композитор не принимает тип окна рабочего стола, поэтому виджет может оказаться "
                         "в обычном слое. Он прозрачный и пропускает клики. Запуск с --x11 кладёт окно ниже остальных "
                         "через XWayland.");

    DeskModel model(platformNote);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("desk"), &model);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule(QStringLiteral("QtConky"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty())
        return 1;

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    const bool desktopType = parser.isSet(QStringLiteral("desktop-type"));
    if (window) {
        auto settle = [window, desktopType, &model] {
            if (!model.widgetEnabled()) {
                window->hide();
                return;
            }
            window->show();
            placeOnDesktop(window);
            applyX11DesktopHints(window, desktopType);
        };
        settle();
        QObject::connect(&model, &DeskModel::widgetEnabledChanged, window, settle);
        QObject::connect(window, &QWindow::visibleChanged, window, [settle](bool visible) {
            if (visible)
                settle();
        });
        QTimer::singleShot(400, window, settle);
        QTimer::singleShot(1200, window, settle);
        for (QScreen *screen : QGuiApplication::screens()) {
            QObject::connect(screen, &QScreen::geometryChanged, window, settle);
        }
    }

    QLocalServer server;
    QLocalServer::removeServer(serverName);
    if (server.listen(serverName)) {
        QObject::connect(&server, &QLocalServer::newConnection, &model, [&server, &model] {
            while (QLocalSocket *client = server.nextPendingConnection()) {
                client->waitForReadyRead(100);
                client->deleteLater();
                emit model.settingsRequested();
            }
        });
    }

    if (parser.isSet(QStringLiteral("settings")))
        QTimer::singleShot(0, &model, [&model] { emit model.settingsRequested(); });

    if (toolMode) {
        const QString shot = parser.value(QStringLiteral("screenshot"));
        QTimer::singleShot(30000, &app, &QCoreApplication::quit);
        QObject::connect(&model, &DeskModel::warmupFinished, &app, [&app, &model, window, shot] {
            QTimer::singleShot(400, &app, [&app, &model, window, shot] {
                QTextStream out(stdout);
                out << model.statusLine() << Qt::endl;
                if (window) {
                    const QRect g = window->geometry();
                    out << "экран: " << window->screen()->name() << " " << g.width() << "x" << g.height()
                        << "+" << g.x() << "+" << g.y() << " " << QGuiApplication::platformName() << Qt::endl;
                }
                if (window && !shot.isEmpty()) {
                    const QImage raw = window->grabWindow();
                    QImage framed(raw.size(), QImage::Format_ARGB32_Premultiplied);
                    framed.fill(QColor(QStringLiteral("#1b2430")));
                    QPainter painter(&framed);
                    painter.drawImage(0, 0, raw);
                    painter.end();
                    framed.save(shot);
                }
                QCoreApplication::quit();
            });
        });
    }

    return app.exec();
}
