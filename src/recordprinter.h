#pragma once

#include <QColor>
#include <QHash>
#include <QImage>
#include <QList>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QStringList>

class QPainter;

namespace RecordPrinter {

enum class LayoutMode {
    Table,
    Cards,
};

enum class Orientation {
    Auto,
    Portrait,
    Landscape,
};

enum class PaperSize {
    A4,
    Letter,
};

struct PrintOptions {
    LayoutMode layoutMode = LayoutMode::Table;
    Orientation orientation = Orientation::Auto;
    PaperSize paperSize = PaperSize::A4;
    bool includeImages = true;
    bool includeFooter = true;
    bool includeRecordNumbers = true;
    QColor accentColor = QColor(QStringLiteral("#2563eb"));
    // Optional explicit page size in points (e.g., overridden by the print portal).
    QSizeF customPageSizePt;
};

struct PrintField {
    int id = 0;
    QString name;
    QString datatype;
    QString operation;
    bool hasFooter = false;
    double footerValue = 0.0;
    int contentWidth = 120;
};

struct PrintCell {
    QString datatype;
    QString rawValue;
    bool isNumeric = false;
    double numericValue = 0.0;
    QString badgeColor;
    int imageBlobId = 0;
    QString fileName;
    QString fileExt;
};

struct PrintRecord {
    int recordIndex = 0;
    QString updatedAt;
    QList<PrintCell> cells;
};

struct PrintJob {
    QString tableName;
    QString databaseName;
    QString scopeLabel;
    QString filterSummary;
    QString generatedAt;
    bool rightToLeft = false;
    bool hasFooterRow = false;
    QList<PrintField> fields;
    QList<PrintRecord> records;
    QHash<int, QImage> blobImages;
};

struct CardPlacement {
    int recordIdx = -1; // Index into job.records
    QRectF rectPt;
};

struct PageLayout {
    // Table mode: indices into job.records and computed row heights in points.
    QList<int> rowIndices;
    QList<double> rowHeightsPt;
    bool showFooterRow = false;

    // Cards mode: placed record cards and optional summary card rect.
    QList<CardPlacement> cards;
    bool showSummaryCard = false;
    QRectF summaryCardRectPt;
};

struct DocumentLayout {
    PrintJob job;
    PrintOptions options;
    QSizeF pageSizePt;
    bool effectiveLandscape = false;
    double marginPt = 32.0;

    // Table mode column geometry (visible field indices + widths in points).
    QList<int> visibleFieldIndices;
    double numberColWidthPt = 0.0;
    QList<double> columnWidthsPt;
    double tableHeaderHeightPt = 24.0;
    double footerRowHeightPt = 24.0;

    QList<PageLayout> pages;

    int pageCount() const { return pages.size(); }
};

QSizeF resolvePageSizePt(const PrintOptions &options, bool landscape);
bool resolveLandscape(const PrintJob &job, const PrintOptions &options);
DocumentLayout paginate(const PrintJob &job, const PrintOptions &options);
void paintPage(QPainter *painter, const DocumentLayout &layout, int pageIndex, const QRectF &targetRect);
bool renderToPdf(const PrintJob &job, const PrintOptions &options, const QString &filePath, QString *errorOut = nullptr);

QString formatCellText(const PrintCell &cell);
QString formatFooterText(const PrintField &field);
PaperSize defaultPaperSizeForLocale();

} // namespace RecordPrinter
