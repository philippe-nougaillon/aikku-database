#pragma once

#include <QColor>
#include <QPointer>
#include <QQuickPaintedItem>

#include "recordprinter.h"

class Backend;

// Renders a live WYSIWYG preview of the printed record list using the exact
// same RecordPrinter layout and paint routine used for PDF/printer output.
class PrintPreviewItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend *sourceBackend READ sourceBackend WRITE setSourceBackend NOTIFY sourceBackendChanged)
    Q_PROPERTY(QString scope READ scope WRITE setScope NOTIFY optionsChanged)
    Q_PROPERTY(QString layoutMode READ layoutMode WRITE setLayoutMode NOTIFY optionsChanged)
    Q_PROPERTY(QString orientation READ orientation WRITE setOrientation NOTIFY optionsChanged)
    Q_PROPERTY(QString paperSize READ paperSize WRITE setPaperSize NOTIFY optionsChanged)
    Q_PROPERTY(bool includeImages READ includeImages WRITE setIncludeImages NOTIFY optionsChanged)
    Q_PROPERTY(bool includeFooter READ includeFooter WRITE setIncludeFooter NOTIFY optionsChanged)
    Q_PROPERTY(bool includeRecordNumbers READ includeRecordNumbers WRITE setIncludeRecordNumbers NOTIFY optionsChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY optionsChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY optionsChanged)
    Q_PROPERTY(int currentPage READ currentPage WRITE setCurrentPage NOTIFY currentPageChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY layoutChanged)
    Q_PROPERTY(int recordCount READ recordCount NOTIFY layoutChanged)
    Q_PROPERTY(bool effectiveLandscape READ effectiveLandscape NOTIFY layoutChanged)
    Q_PROPERTY(double pageAspectRatio READ pageAspectRatio NOTIFY layoutChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
    explicit PrintPreviewItem(QQuickItem *parent = nullptr);

    static void registerQmlType();

    Backend *sourceBackend() const { return m_backend; }
    void setSourceBackend(Backend *backend);

    QString scope() const { return m_scope; }
    void setScope(const QString &scope);

    QString layoutMode() const { return m_layoutMode; }
    void setLayoutMode(const QString &mode);

    QString orientation() const { return m_orientation; }
    void setOrientation(const QString &orientation);

    QString paperSize() const { return m_paperSize; }
    void setPaperSize(const QString &paperSize);

    bool includeImages() const { return m_includeImages; }
    void setIncludeImages(bool include);

    bool includeFooter() const { return m_includeFooter; }
    void setIncludeFooter(bool include);

    bool includeRecordNumbers() const { return m_includeRecordNumbers; }
    void setIncludeRecordNumbers(bool include);

    QColor accentColor() const { return m_accentColor; }
    void setAccentColor(const QColor &color);

    QString language() const { return m_language; }
    void setLanguage(const QString &language);

    int currentPage() const { return m_currentPage; }
    void setCurrentPage(int page);

    int pageCount() const { return m_layout.pageCount(); }
    int recordCount() const { return m_layout.job.records.size(); }
    bool effectiveLandscape() const { return m_layout.effectiveLandscape; }
    double pageAspectRatio() const;

    bool active() const { return m_active; }
    void setActive(bool active);

    Q_INVOKABLE void refresh();

    void paint(QPainter *painter) override;

signals:
    void sourceBackendChanged();
    void optionsChanged();
    void currentPageChanged();
    void layoutChanged();
    void activeChanged();

private:
    void rebuildLayout();

    QPointer<Backend> m_backend;
    QString m_scope = QStringLiteral("filtered");
    QString m_layoutMode = QStringLiteral("table");
    QString m_orientation = QStringLiteral("auto");
    QString m_paperSize = QStringLiteral("a4");
    bool m_includeImages = true;
    bool m_includeFooter = true;
    bool m_includeRecordNumbers = true;
    QColor m_accentColor = QColor(QStringLiteral("#2563eb"));
    QString m_language;
    int m_currentPage = 0;
    bool m_active = false;

    RecordPrinter::DocumentLayout m_layout;
};
