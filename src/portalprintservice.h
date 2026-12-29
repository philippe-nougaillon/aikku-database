#pragma once

#include <QEventLoopLocker>
#include <QTemporaryFile>
#include <QVariantMap>
#include <memory>

#include "printservice.h"

class QDBusPendingCallWatcher;

// Native Linux printing via xdg-desktop-portal (org.freedesktop.portal.Print).
// Calls PreparePrint so the user picks a printer and page setup natively, renders
// the formatted PDF with RecordPrinter, and submits the file descriptor to Print.
class PortalPrintService : public PrintService {
    Q_OBJECT

public:
    explicit PortalPrintService(QObject *parent = nullptr);
    ~PortalPrintService() override;

    void printDocument(const QString &title,
                       const RecordPrinter::PrintJob &job,
                       const RecordPrinter::PrintOptions &options) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    enum class Stage {
        Idle,
        PreparePrint,
        Print,
    };

    bool connectToRequestPath(const QString &path);
    void disconnectRequestPath();
    void closePendingRequest();
    void clearPending();
    void submitPdfToPortal(uint token, const QVariantMap &portalPageSetup);

    Stage m_stage = Stage::Idle;
    QString m_pendingPath;
    int m_generation = 0;
    QDBusPendingCallWatcher *m_pendingWatcher = nullptr;

    QString m_title;
    RecordPrinter::PrintJob m_job;
    RecordPrinter::PrintOptions m_options;
    std::unique_ptr<QTemporaryFile> m_tempPdf;
    std::unique_ptr<QEventLoopLocker> m_loopLocker;
};
