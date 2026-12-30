// aikku-database — SQLite custom tables manager inspired by Aikku Access.

#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "blobimageprovider.h"
#include "cli.h"
#include "portalfilepicker.h"
#include "portalprintservice.h"
#include "printpreviewitem.h"
#include "theme.h"
#include "translator.h"

namespace {
class ActivityEventFilter : public QObject {
public:
    explicit ActivityEventFilter(Backend *backend, QObject *parent = nullptr)
        : QObject(parent), m_backend(backend) {}

    bool eventFilter(QObject *watched, QEvent *event) override {
        switch (event->type()) {
        case QEvent::KeyPress:
        case QEvent::MouseButtonPress:
        case QEvent::MouseMove:
        case QEvent::Wheel:
        case QEvent::TouchBegin:
            m_backend->resetIdleTimer();
            break;
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    Backend *m_backend;
};
} // namespace

int main(int argc, char *argv[]) {
    const bool headless = Cli::isHeadlessCommand(argc, argv);
    if (headless)
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("aikku-database"));
    app.setApplicationVersion(QStringLiteral("1.1.1"));

    const QStringList args = app.arguments();
    if (args.size() >= 2 &&
        (args.at(1) == QLatin1String("tables") ||
         args.at(1) == QLatin1String("check") ||
         args.at(1) == QLatin1String("import") ||
         args.at(1) == QLatin1String("export") ||
         args.at(1) == QLatin1String("print") ||
         args.at(1) == QLatin1String("sql") ||
         args.at(1) == QLatin1String("ask") ||
         args.at(1) == QLatin1String("skill") ||
         args.at(1) == QLatin1String("help") ||
         args.at(1) == QLatin1String("--help") ||
         args.at(1) == QLatin1String("-h") ||
         args.at(1) == QLatin1String("--version") ||
         args.at(1) == QLatin1String("-v"))) {
        return Cli::run(args);
    }

    // Matches the window to aikku-database.desktop (or the Flatpak app ID when
    // sandboxed), so the compositor (Wayland app_id) and launcher pick up the
    // installed icon. The compiled-in copy covers a run from build/, and needs
    // qt6-svg's icon engine.
    const QString desktopId = qEnvironmentVariable("FLATPAK_ID", QStringLiteral("aikku-database"));
    app.setDesktopFileName(desktopId);
    app.setWindowIcon(QIcon::fromTheme(desktopId, QIcon(QStringLiteral(":/aikku-database.svg"))));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    // Parse optional GUI flags: [open] [file.sqlite|file.csv], --db <path>, --demo, --screenshot <file>.
    QString initialDbPath;
    QString initialCsvPath;
    QString screenshotPath;
    QString demoPreset;
    bool loadDemo = false;

    for (int i = 1; i < args.size(); ++i) {
        const QString a = args.at(i);
        if (a == QLatin1String("open")) {
            continue;
        } else if (a == QLatin1String("--db") && i + 1 < args.size()) {
            initialDbPath = args.at(++i);
        } else if (a == QLatin1String("--screenshot") && i + 1 < args.size()) {
            screenshotPath = args.at(++i);
        } else if (a == QLatin1String("--demo")) {
            loadDemo = true;
            demoPreset = QStringLiteral("inventory");
        } else if (a.startsWith(QLatin1String("--demo="))) {
            loadDemo = true;
            demoPreset = a.mid(7);
        } else if (!a.startsWith(QLatin1String("-"))) {
            if (a.endsWith(QLatin1String(".csv"), Qt::CaseInsensitive))
                initialCsvPath = a;
            else
                initialDbPath = a;
        }
    }

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    // When taking a legacy README screenshot offscreen with --demo --screenshot,
    // use a non-existent theme path so the default #FFD60A accent is used reproducibly.
    // For `omarchy agent look app`, read the active (or overridden) Omarchy theme.
    const QString lookShot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT");
    Theme theme(lookShot.isEmpty() && loadDemo && !screenshotPath.isEmpty()
                    ? QStringLiteral("/nonexistent-omarchy-theme")
                    : QString());
    PortalFilePicker picker;
    PortalPrintService printService;
    Backend backend(initialDbPath, &picker, &printService);
    ActivityEventFilter activityFilter(&backend);
    app.installEventFilter(&activityFilter);

    PrintPreviewItem::registerQmlType();

    if (loadDemo && !backend.isLocked() && backend.tableCount() == 0) {
        backend.createSampleTable(demoPreset);
        backend.clearMessages();
    }
    if (!initialCsvPath.isEmpty() && !backend.isLocked())
        backend.importCsvFile(initialCsvPath, 0);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("aikku"), new BlobImageProvider(&backend));
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (!lookShot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2) {
            const int w = size[0].toInt();
            const int h = size[1].toInt();
            if (w > 0 && h > 0 && (window->width() != w || window->height() != h))
                window->resize(w, h);
        }
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, lookShot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(lookShot);
            QCoreApplication::quit();
        });
    } else if (!screenshotPath.isEmpty()) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (!window)
            return 1;
        QTimer::singleShot(250, &app, [window, screenshotPath, &app]() {
            const QImage img = window->grabWindow();
            img.save(screenshotPath);
            app.quit();
        });
    }

    return app.exec();
}
