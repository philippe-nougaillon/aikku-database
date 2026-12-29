#pragma once

#include <QObject>
#include <QString>

#include "recordprinter.h"

// Abstract print service interface so production code uses xdg-desktop-portal's
// Print interface over D-Bus while tests inject a fake print service.
class PrintService : public QObject {
    Q_OBJECT

public:
    explicit PrintService(QObject *parent = nullptr) : QObject(parent) {}
    ~PrintService() override = default;

    virtual void printDocument(const QString &title,
                               const RecordPrinter::PrintJob &job,
                               const RecordPrinter::PrintOptions &options) = 0;

signals:
    void printSucceeded(const QString &title);
    void printCanceled();
    void failed(const QString &message);
};
