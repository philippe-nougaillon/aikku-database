#include "portalprintservice.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QDir>
#include <QFile>
#include <QRandomGenerator>

namespace {
QString printPortalToken() {
    return QStringLiteral("aikku_print_%1").arg(QRandomGenerator::global()->generate());
}

QVariantMap unpackVariantMap(const QVariant &value) {
    if (value.metaType().id() == QMetaType::QVariantMap)
        return value.toMap();
    if (value.canConvert<QDBusArgument>()) {
        QVariantMap out;
        const auto arg = value.value<QDBusArgument>();
        arg >> out;
        return out;
    }
    return {};
}

constexpr double kMmToPt = 72.0 / 25.4;
} // namespace

PortalPrintService::PortalPrintService(QObject *parent) : PrintService(parent) {}

PortalPrintService::~PortalPrintService() {
    clearPending();
}

bool PortalPrintService::connectToRequestPath(const QString &path) {
    m_pendingPath = path;
    return QDBusConnection::sessionBus().connect(
        QStringLiteral("org.freedesktop.portal.Desktop"), m_pendingPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
        this, SLOT(handleResponse(uint,QVariantMap)));
}

void PortalPrintService::disconnectRequestPath() {
    if (m_pendingPath.isEmpty())
        return;
    QDBusConnection::sessionBus().disconnect(
        QStringLiteral("org.freedesktop.portal.Desktop"), m_pendingPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
        this, SLOT(handleResponse(uint,QVariantMap)));
    m_pendingPath.clear();
}

void PortalPrintService::closePendingRequest() {
    if (m_pendingPath.isEmpty())
        return;
    QDBusInterface request(QStringLiteral("org.freedesktop.portal.Desktop"), m_pendingPath,
                           QStringLiteral("org.freedesktop.portal.Request"),
                           QDBusConnection::sessionBus());
    request.asyncCall(QStringLiteral("Close"));
}

void PortalPrintService::clearPending() {
    if (m_pendingWatcher) {
        m_pendingWatcher->deleteLater();
        m_pendingWatcher = nullptr;
    }
    disconnectRequestPath();
    m_stage = Stage::Idle;
    m_tempPdf.reset();
    m_loopLocker.reset();
}

void PortalPrintService::printDocument(const QString &title,
                                       const RecordPrinter::PrintJob &job,
                                       const RecordPrinter::PrintOptions &options) {
    if (m_stage != Stage::Idle) {
        closePendingRequest();
        clearPending();
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusInterface portal(QStringLiteral("org.freedesktop.portal.Desktop"),
                          QStringLiteral("/org/freedesktop/portal/desktop"),
                          QStringLiteral("org.freedesktop.portal.Print"),
                          bus);
    if (!portal.isValid()) {
        emit failed(tr("The XDG desktop print portal is not available. You can save as PDF instead."));
        return;
    }

    m_title = title;
    m_job = job;
    m_options = options;

    const bool landscape = RecordPrinter::resolveLandscape(job, options);
    const bool isLetter = (options.paperSize == RecordPrinter::PaperSize::Letter);

    QVariantMap settings;
    QVariantMap pageSetup;
    pageSetup.insert(QStringLiteral("PPDName"), isLetter ? QStringLiteral("Letter") : QStringLiteral("A4"));
    pageSetup.insert(QStringLiteral("DisplayName"), isLetter ? QStringLiteral("US Letter") : QStringLiteral("A4"));
    pageSetup.insert(QStringLiteral("Width"), isLetter ? 215.9 : 210.0);
    pageSetup.insert(QStringLiteral("Height"), isLetter ? 279.4 : 297.0);
    pageSetup.insert(QStringLiteral("Orientation"),
                     landscape ? QStringLiteral("landscape") : QStringLiteral("portrait"));

    const QString token = printPortalToken();
    QVariantMap portalOptions;
    portalOptions.insert(QStringLiteral("handle_token"), token);
    portalOptions.insert(QStringLiteral("modal"), true);
    portalOptions.insert(QStringLiteral("accept_label"), tr("Print"));

    QString sender = bus.baseService().mid(1);
    sender.replace(QLatin1Char('.'), QLatin1Char('_'));
    const QString predictedPath =
        QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);

    m_stage = Stage::PreparePrint;
    m_loopLocker = std::make_unique<QEventLoopLocker>();
    if (!connectToRequestPath(predictedPath)) {
        clearPending();
        emit failed(tr("Could not listen for the print portal response."));
        return;
    }

    const int generation = ++m_generation;
    auto *watcher = new QDBusPendingCallWatcher(
        portal.asyncCall(QStringLiteral("PreparePrint"), QString(), title, settings, pageSetup, portalOptions),
        this);
    m_pendingWatcher = watcher;

    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, generation]() {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_pendingWatcher == watcher)
            m_pendingWatcher = nullptr;

        if (generation != m_generation || m_stage != Stage::PreparePrint)
            return;

        if (reply.isError()) {
            clearPending();
            emit failed(tr("The print portal failed: %1").arg(reply.error().message()));
            return;
        }

        const QString actualPath = reply.value().path();
        if (actualPath != m_pendingPath) {
            disconnectRequestPath();
            if (!connectToRequestPath(actualPath)) {
                clearPending();
                emit failed(tr("Could not listen for the print portal response."));
            }
        }
    });
}

void PortalPrintService::submitPdfToPortal(uint token, const QVariantMap &portalPageSetup) {
    RecordPrinter::PrintOptions finalOpts = m_options;

    // Respect paper size & orientation if the user adjusted them inside the system print dialog.
    const double widthMm = portalPageSetup.value(QStringLiteral("Width")).toDouble();
    const double heightMm = portalPageSetup.value(QStringLiteral("Height")).toDouble();
    const QString orient = portalPageSetup.value(QStringLiteral("Orientation")).toString().toLower();
    if (orient == QLatin1String("landscape") || orient == QLatin1String("reverse-landscape")) {
        finalOpts.orientation = RecordPrinter::Orientation::Landscape;
    } else if (orient == QLatin1String("portrait") || orient == QLatin1String("reverse-portrait")) {
        finalOpts.orientation = RecordPrinter::Orientation::Portrait;
    }
    if (widthMm > 50.0 && heightMm > 50.0) {
        const bool wantLandscape = RecordPrinter::resolveLandscape(m_job, finalOpts);
        const double shortPt = std::min(widthMm, heightMm) * kMmToPt;
        const double longPt = std::max(widthMm, heightMm) * kMmToPt;
        finalOpts.customPageSizePt = wantLandscape ? QSizeF(longPt, shortPt) : QSizeF(shortPt, longPt);
    }

    m_tempPdf = std::make_unique<QTemporaryFile>(QDir::tempPath() + QStringLiteral("/aikku-print-XXXXXX.pdf"));
    if (!m_tempPdf->open()) {
        clearPending();
        emit failed(tr("Could not create temporary PDF file for printing."));
        return;
    }
    const QString pdfPath = m_tempPdf->fileName();
    m_tempPdf->close();

    QString renderErr;
    if (!RecordPrinter::renderToPdf(m_job, finalOpts, pdfPath, &renderErr)) {
        clearPending();
        emit failed(renderErr.isEmpty() ? tr("Could not render PDF for printing.") : renderErr);
        return;
    }

    QFile pdfFile(pdfPath);
    if (!pdfFile.open(QIODevice::ReadOnly)) {
        clearPending();
        emit failed(tr("Could not open rendered PDF for printing."));
        return;
    }

    QDBusUnixFileDescriptor fd(pdfFile.handle());
    pdfFile.close();
    if (!fd.isValid()) {
        clearPending();
        emit failed(tr("Could not pass rendered PDF to the print portal."));
        return;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusInterface portal(QStringLiteral("org.freedesktop.portal.Desktop"),
                          QStringLiteral("/org/freedesktop/portal/desktop"),
                          QStringLiteral("org.freedesktop.portal.Print"),
                          bus);
    if (!portal.isValid()) {
        clearPending();
        emit failed(tr("The XDG desktop print portal is not available. You can save as PDF instead."));
        return;
    }

    const QString handleToken = printPortalToken();
    QVariantMap printOptions;
    printOptions.insert(QStringLiteral("handle_token"), handleToken);
    printOptions.insert(QStringLiteral("token"), token);
    printOptions.insert(QStringLiteral("modal"), true);

    QString sender = bus.baseService().mid(1);
    sender.replace(QLatin1Char('.'), QLatin1Char('_'));
    const QString predictedPath =
        QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, handleToken);

    disconnectRequestPath();
    m_stage = Stage::Print;
    if (!connectToRequestPath(predictedPath)) {
        clearPending();
        emit failed(tr("Could not listen for the print portal response."));
        return;
    }

    const int generation = ++m_generation;
    auto *watcher = new QDBusPendingCallWatcher(
        portal.asyncCall(QStringLiteral("Print"), QString(), m_title, QVariant::fromValue(fd), printOptions),
        this);
    m_pendingWatcher = watcher;

    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, generation]() {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_pendingWatcher == watcher)
            m_pendingWatcher = nullptr;

        if (generation != m_generation || m_stage != Stage::Print)
            return;

        if (reply.isError()) {
            clearPending();
            emit failed(tr("The print portal failed: %1").arg(reply.error().message()));
            return;
        }

        const QString actualPath = reply.value().path();
        if (actualPath != m_pendingPath) {
            disconnectRequestPath();
            if (!connectToRequestPath(actualPath)) {
                clearPending();
                emit failed(tr("Could not listen for the print portal response."));
            }
        }
    });
}

void PortalPrintService::handleResponse(uint response, const QVariantMap &results) {
    const Stage stage = m_stage;
    if (stage == Stage::Idle)
        return;

    if (response == 1) {
        clearPending();
        emit printCanceled();
        return;
    }
    if (response != 0) {
        clearPending();
        emit failed(tr("Printing failed in the desktop print dialog."));
        return;
    }

    if (stage == Stage::PreparePrint) {
        const uint token = results.value(QStringLiteral("token")).toUInt();
        const QVariantMap pageSetup = unpackVariantMap(results.value(QStringLiteral("page-setup")));
        submitPdfToPortal(token, pageSetup);
    } else if (stage == Stage::Print) {
        const QString title = m_title;
        clearPending();
        emit printSucceeded(title);
    }
}
