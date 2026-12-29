#include "recordprinter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QLocale>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

namespace RecordPrinter {
namespace {

constexpr double kA4WidthPt = 595.28;
constexpr double kA4HeightPt = 841.89;
constexpr double kLetterWidthPt = 612.0;
constexpr double kLetterHeightPt = 792.0;

constexpr double kMarginPt = 34.0;
constexpr double kFirstPageHeaderHeightPt = 58.0;
constexpr double kContinuationHeaderHeightPt = 24.0;
constexpr double kPageFooterHeightPt = 22.0;
constexpr double kTableHeaderHeightPt = 24.0;
constexpr double kTableFooterHeightPt = 26.0;
constexpr double kCellPadX = 6.0;
constexpr double kCellPadY = 4.5;
constexpr double kThumbSizePt = 26.0;
constexpr double kCardThumbSizePt = 52.0;

struct Strings {
    Q_DECLARE_TR_FUNCTIONS(RecordPrinter)
};

QColor printFriendlyAccent(const QColor &raw) {
    if (!raw.isValid())
        return QColor(QStringLiteral("#2563eb"));
    // Ensure strong contrast on white paper (many dark themes use bright yellow or pastel accents).
    const double lum = 0.2126 * raw.redF() + 0.7152 * raw.greenF() + 0.0722 * raw.blueF();
    if (lum > 0.52) {
        QColor darkened = raw.toHsl();
        darkened.setHslF(darkened.hslHueF(),
                         std::min(1.0, darkened.hslSaturationF() * 0.9),
                         0.36);
        return darkened.toRgb();
    }
    return raw;
}

bool isNumericDatatype(const QString &datatype) {
    return datatype == QLatin1String("Number") ||
           datatype == QLatin1String("Euros") ||
           datatype == QLatin1String("Formula");
}

QColor fileBadgeColor(const QString &ext) {
    const QString e = ext.trimmed().toUpper();
    if (e == QLatin1String("PDF"))
        return QColor(QStringLiteral("#b91c1c"));
    if (e == QLatin1String("DOC") || e == QLatin1String("DOCX") ||
        e == QLatin1String("ODT") || e == QLatin1String("RTF"))
        return QColor(QStringLiteral("#2563eb"));
    if (e == QLatin1String("XLS") || e == QLatin1String("XLSX") ||
        e == QLatin1String("ODS") || e == QLatin1String("CSV"))
        return QColor(QStringLiteral("#15803d"));
    if (e == QLatin1String("ZIP") || e == QLatin1String("TAR") ||
        e == QLatin1String("GZ") || e == QLatin1String("7Z") || e == QLatin1String("RAR"))
        return QColor(QStringLiteral("#b45309"));
    return QColor(QStringLiteral("#475569"));
}

const QPaintDevice *reference72DpiDevice() {
    static const QImage device = [] {
        QImage img(1, 1, QImage::Format_ARGB32);
        img.setDotsPerMeterX(2835); // 72 DPI: 1 pt == 1.0 coordinate unit.
        img.setDotsPerMeterY(2835);
        return img;
    }();
    return &device;
}

QFont makeMetricFont(double pointSize, QFont::Weight weight = QFont::Normal, bool monospace = false) {
    QFont f;
    if (monospace)
        f.setStyleHint(QFont::Monospace);
    f.setPointSizeF(pointSize);
    f.setWeight(weight);
    return f;
}

QFont makePaintFont(const QPainter *painter, double pointSize,
                    QFont::Weight weight = QFont::Normal, bool monospace = false) {
    QFont f;
    if (monospace)
        f.setStyleHint(QFont::Monospace);
    const double devDpi = (painter && painter->device() && painter->device()->logicalDpiY() > 0)
                              ? static_cast<double>(painter->device()->logicalDpiY())
                              : 72.0;
    f.setPointSizeF(pointSize * (72.0 / devDpi));
    f.setWeight(weight);
    return f;
}

QFontMetricsF metricFm(double pointSize, QFont::Weight weight = QFont::Normal, bool monospace = false) {
    return QFontMetricsF(makeMetricFont(pointSize, weight, monospace), reference72DpiDevice());
}

QString starsString(double numericValue) {
    const int n = std::clamp(static_cast<int>(std::lround(numericValue)), 0, 5);
    QString out;
    out.reserve(5);
    for (int i = 1; i <= 5; ++i)
        out += (i <= n) ? QChar(0x2605) : QChar(0x2606);
    return out;
}

QString elideToMaxLines(const QString &text, const QFontMetricsF &fm, double maxWidth, int maxLines) {
    if (text.isEmpty() || maxWidth <= 8.0)
        return text;
    const QString singleLine = text.simplified();
    if (fm.horizontalAdvance(singleLine) <= maxWidth)
        return singleLine;
    if (maxLines <= 1)
        return fm.elidedText(singleLine, Qt::ElideRight, maxWidth);
    // Approximate budget for wrapped lines and elide only when clearly over maxLines.
    const double budget = maxWidth * (maxLines - 0.15);
    if (fm.horizontalAdvance(singleLine) <= budget)
        return singleLine;
    return fm.elidedText(singleLine, Qt::ElideRight, budget);
}

double measureWrappedTextHeight(const QString &text, const QFontMetricsF &fm, double maxWidth, int maxLines) {
    const double lineH = fm.lineSpacing();
    if (text.isEmpty() || maxWidth <= 8.0)
        return lineH;
    const QString clipped = elideToMaxLines(text, fm, maxWidth, maxLines);
    const QRectF bounds = fm.boundingRect(QRectF(0.0, 0.0, maxWidth, lineH * maxLines + 4.0),
                                          Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                                          clipped);
    return std::clamp(bounds.height(), lineH, lineH * maxLines + 2.0);
}

QRectF mirrorRect(const QRectF &r, double areaLeft, double areaWidth, bool rtl) {
    if (!rtl)
        return r;
    const double relLeft = r.left() - areaLeft;
    return QRectF(areaLeft + areaWidth - relLeft - r.width(), r.top(), r.width(), r.height());
}

void drawRoundedThumbnail(QPainter *painter, const QImage &img, const QRectF &rect, double radiusPt) {
    painter->save();
    QPainterPath clipPath;
    clipPath.addRoundedRect(rect, radiusPt, radiusPt);
    painter->setClipPath(clipPath);
    painter->fillRect(rect, QColor(QStringLiteral("#f1f5f9")));

    if (!img.isNull() && img.width() > 0 && img.height() > 0) {
        const double srcAspect = static_cast<double>(img.width()) / static_cast<double>(img.height());
        const double dstAspect = rect.width() / rect.height();
        QRectF srcRect(0.0, 0.0, img.width(), img.height());
        if (srcAspect > dstAspect) {
            const double cropW = img.height() * dstAspect;
            srcRect.setX((img.width() - cropW) * 0.5);
            srcRect.setWidth(cropW);
        } else if (srcAspect < dstAspect) {
            const double cropH = img.width() / dstAspect;
            srcRect.setY((img.height() - cropH) * 0.5);
            srcRect.setHeight(cropH);
        }
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter->drawImage(rect, img, srcRect);
    }
    painter->restore();

    painter->save();
    painter->setPen(QPen(QColor(QStringLiteral("#cbd5e1")), 0.6));
    painter->setBrush(Qt::NoBrush);
    painter->drawRoundedRect(rect, radiusPt, radiusPt);
    painter->restore();
}

void drawPillBadge(QPainter *painter, const QRectF &area, const QString &text,
                   const QColor &bgColor, const QColor &textColor,
                   const QColor &borderColor, bool alignRight) {
    painter->save();
    const QFont f = makePaintFont(painter, 7.2, QFont::DemiBold);
    painter->setFont(f);
    const QFontMetricsF fm(f, painter->device());
    const double padX = 5.5;
    const double pillH = 13.5;
    const double maxW = std::max(14.0, area.width());
    const double textW = fm.horizontalAdvance(text);
    const double pillW = std::min(maxW, textW + padX * 2.0);
    const double x = alignRight ? (area.right() - pillW) : area.left();
    const double y = area.center().y() - pillH * 0.5;
    const QRectF pillRect(x, y, pillW, pillH);

    painter->setPen(borderColor.isValid() ? QPen(borderColor, 0.6) : Qt::NoPen);
    painter->setBrush(bgColor);
    painter->drawRoundedRect(pillRect, 3.0, 3.0);

    const QString shown = fm.elidedText(text, Qt::ElideRight, std::max(6.0, pillW - padX * 2.0));
    painter->setPen(textColor);
    painter->drawText(pillRect.adjusted(padX * 0.5, 0.0, -padX * 0.5, 0.0),
                      Qt::AlignCenter, shown);
    painter->restore();
}

void drawCellContent(QPainter *painter, const PrintCell &cell, const QRectF &cellRect,
                     const QHash<int, QImage> &blobImages, const QColor &accentColor,
                     bool includeImages, bool rtl) {
    const QRectF inner = cellRect.adjusted(kCellPadX, kCellPadY, -kCellPadX, -kCellPadY);
    if (inner.width() <= 2.0 || inner.height() <= 2.0)
        return;

    // Image cell
    if (cell.datatype == QLatin1String("Image")) {
        if (includeImages && cell.imageBlobId > 0 && blobImages.contains(cell.imageBlobId)) {
            const double side = std::min({kThumbSizePt, inner.width(), inner.height()});
            const double x = rtl ? (inner.right() - side) : inner.left();
            const double y = inner.center().y() - side * 0.5;
            drawRoundedThumbnail(painter, blobImages.value(cell.imageBlobId), QRectF(x, y, side, side), 3.0);
        } else {
            painter->save();
            painter->setFont(makePaintFont(painter, 8.0));
            painter->setPen(QColor(QStringLiteral("#94a3b8")));
            painter->drawText(inner, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter, QStringLiteral("—"));
            painter->restore();
        }
        return;
    }

    // Status pill badge
    if (cell.datatype == QLatin1String("Status") && !cell.rawValue.isEmpty()) {
        const QColor bg = cell.badgeColor.isEmpty() ? QColor(QStringLiteral("#475569")) : QColor(cell.badgeColor);
        drawPillBadge(painter, inner, cell.rawValue, bg, Qt::white, QColor(), rtl);
        return;
    }

    // Yes / No badge
    if (cell.datatype == QLatin1String("YesNo") && !cell.rawValue.isEmpty()) {
        const bool isYes = (cell.rawValue == QLatin1String("true"));
        const QString label = isYes ? Strings::tr("Yes") : Strings::tr("No");
        const QColor bg = isYes ? QColor(QStringLiteral("#dcfce7")) : QColor(QStringLiteral("#f1f5f9"));
        const QColor fg = isYes ? QColor(QStringLiteral("#166534")) : QColor(QStringLiteral("#64748b"));
        const QColor bd = isYes ? QColor(QStringLiteral("#86efac")) : QColor(QStringLiteral("#cbd5e1"));
        drawPillBadge(painter, inner, label, bg, fg, bd, rtl);
        return;
    }

    // File attachment chip
    if (cell.datatype == QLatin1String("File") && !cell.fileName.isEmpty()) {
        painter->save();
        const QFont extFont = makePaintFont(painter, 6.5, QFont::Bold, true);
        const QFontMetricsF extFm(extFont, painter->device());
        const QString ext = cell.fileExt.isEmpty() ? QStringLiteral("FILE") : cell.fileExt;
        const double tagW = std::min(inner.width() * 0.45, extFm.horizontalAdvance(ext) + 7.0);
        const double tagH = 12.5;
        const double tagY = inner.center().y() - tagH * 0.5;
        const double tagX = rtl ? (inner.right() - tagW) : inner.left();
        const QRectF tagRect(tagX, tagY, tagW, tagH);

        painter->setPen(Qt::NoPen);
        painter->setBrush(fileBadgeColor(ext));
        painter->drawRoundedRect(tagRect, 2.2, 2.2);
        painter->setFont(extFont);
        painter->setPen(Qt::white);
        painter->drawText(tagRect, Qt::AlignCenter, ext);

        const QRectF nameRect = rtl
                                    ? QRectF(inner.left(), inner.top(), std::max(0.0, tagRect.left() - inner.left() - 4.0), inner.height())
                                    : QRectF(tagRect.right() + 4.0, inner.top(), std::max(0.0, inner.right() - tagRect.right() - 4.0), inner.height());
        if (nameRect.width() > 6.0) {
            const QFont nameFont = makePaintFont(painter, 7.8);
            painter->setFont(nameFont);
            painter->setPen(QColor(QStringLiteral("#334155")));
            const QFontMetricsF nameFm(nameFont, painter->device());
            painter->drawText(nameRect, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                              nameFm.elidedText(cell.fileName, Qt::ElideMiddle, nameRect.width()));
        }
        painter->restore();
        return;
    }

    // Stars cell
    if (cell.datatype == QLatin1String("Stars") && !cell.rawValue.isEmpty()) {
        painter->save();
        const QFont f = makePaintFont(painter, 8.5);
        painter->setFont(f);
        const int n = std::clamp(static_cast<int>(std::lround(cell.numericValue)), 0, 5);
        const QFontMetricsF fm(f, painter->device());
        const double starW = fm.horizontalAdvance(QChar(0x2605)) + 0.5;
        const double totalW = starW * 5.0;
        double x = rtl ? (inner.right() - totalW) : inner.left();
        for (int i = 1; i <= 5; ++i) {
            painter->setPen(i <= n ? QColor(QStringLiteral("#d97706")) : QColor(QStringLiteral("#cbd5e1")));
            painter->drawText(QRectF(x, inner.top(), starW + 1.0, inner.height()),
                              Qt::AlignLeft | Qt::AlignVCenter,
                              QString(i <= n ? QChar(0x2605) : QChar(0x2606)));
            x += starW;
        }
        painter->restore();
        return;
    }

    // Standard / Numeric / Euros / Formula / Date / Tags / URL / Email
    const QString display = formatCellText(cell);
    const bool isEmpty = (display == QLatin1String("—"));
    const bool isFormula = (cell.datatype == QLatin1String("Formula"));
    const bool isNum = isNumericDatatype(cell.datatype);

    painter->save();
    const QFont f = makePaintFont(painter, 8.2, isFormula ? QFont::DemiBold : QFont::Normal);
    painter->setFont(f);
    if (isEmpty)
        painter->setPen(QColor(QStringLiteral("#94a3b8")));
    else if (isFormula)
        painter->setPen(accentColor);
    else
        painter->setPen(QColor(QStringLiteral("#0f172a")));

    const QFontMetricsF fm(f, painter->device());
    const QString shown = elideToMaxLines(display, fm, inner.width(), 3);
    int align = Qt::AlignVCenter | Qt::TextWordWrap;
    if (isNum)
        align |= (rtl ? Qt::AlignLeft : Qt::AlignRight);
    else
        align |= (rtl ? Qt::AlignRight : Qt::AlignLeft);

    painter->drawText(inner, align, shown);
    painter->restore();
}

double computeCardHeightPt(const PrintJob &job, const PrintOptions &options,
                           int recordIdx, double cardWidthPt) {
    const PrintRecord &rec = job.records.at(recordIdx);
    const double headerH = 24.0;
    const double pad = 9.0;

    bool hasThumb = false;
    if (options.includeImages) {
        for (int i = 0; i < job.fields.size() && i < rec.cells.size(); ++i) {
            if (job.fields.at(i).datatype == QLatin1String("Image") &&
                rec.cells.at(i).imageBlobId > 0 &&
                job.blobImages.contains(rec.cells.at(i).imageBlobId)) {
                hasThumb = true;
                break;
            }
        }
    }

    const double bodyW = cardWidthPt - pad * 2.0 - (hasThumb ? (kCardThumbSizePt + 10.0) : 0.0);
    const double labelColW = std::clamp(bodyW * 0.34, 52.0, 96.0);
    const double valueColW = std::max(48.0, bodyW - labelColW - 6.0);

    const QFontMetricsF valFm = metricFm(8.0);

    // Find primary text field & optional first status field shown in card header (skipped in body to avoid duplication).
    int titleFieldIdx = -1;
    int statusFieldIdx = -1;
    for (int i = 0; i < job.fields.size() && i < rec.cells.size(); ++i) {
        const QString &dt = job.fields.at(i).datatype;
        if (titleFieldIdx < 0 && dt != QLatin1String("Image") && dt != QLatin1String("Status") && !rec.cells.at(i).rawValue.isEmpty())
            titleFieldIdx = i;
        if (statusFieldIdx < 0 && dt == QLatin1String("Status") && !rec.cells.at(i).rawValue.isEmpty())
            statusFieldIdx = i;
    }

    double rowsH = 0.0;
    int shownFields = 0;
    for (int i = 0; i < job.fields.size() && i < rec.cells.size(); ++i) {
        if (i == titleFieldIdx || i == statusFieldIdx)
            continue;
        if (job.fields.at(i).datatype == QLatin1String("Image"))
            continue;
        const PrintCell &cell = rec.cells.at(i);
        double rowH = 14.5;
        if (cell.datatype != QLatin1String("Status") &&
            cell.datatype != QLatin1String("YesNo") &&
            cell.datatype != QLatin1String("Stars") &&
            cell.datatype != QLatin1String("File")) {
            const double textH = measureWrappedTextHeight(formatCellText(cell), valFm, valueColW, 2);
            rowH = std::max(14.5, textH + 3.0);
        }
        rowsH += rowH + 2.0;
        ++shownFields;
    }
    if (shownFields == 0)
        rowsH = 16.0;

    const double contentH = std::max(rowsH, hasThumb ? kCardThumbSizePt : 0.0);
    return headerH + pad + contentH + pad;
}

void drawHeaderAndFooter(QPainter *painter, const DocumentLayout &layout, int pageIndex) {
    const double pageW = layout.pageSizePt.width();
    const double pageH = layout.pageSizePt.height();
    const double m = layout.marginPt;
    const double contentW = pageW - m * 2.0;
    const bool rtl = layout.job.rightToLeft;
    const QColor accent = printFriendlyAccent(layout.options.accentColor);

    if (pageIndex == 0) {
        // Accent top stripe
        painter->save();
        painter->setPen(Qt::NoPen);
        painter->setBrush(accent);
        painter->drawRoundedRect(QRectF(m, m, contentW, 3.0), 1.5, 1.5);

        // Table Title
        const QFont titleFont = makePaintFont(painter, 16.5, QFont::Bold);
        painter->setFont(titleFont);
        painter->setPen(QColor(QStringLiteral("#0f172a")));
        const QRectF titleRect(m, m + 9.0, contentW * 0.68, 22.0);
        const QRectF mTitleRect = mirrorRect(titleRect, m, contentW, rtl);
        const QFontMetricsF titleFm(titleFont, painter->device());
        painter->drawText(mTitleRect, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                          titleFm.elidedText(layout.job.tableName, Qt::ElideRight, mTitleRect.width()));

        // Right-hand date & database name
        const QFont metaFont = makePaintFont(painter, 7.8);
        painter->setFont(metaFont);
        painter->setPen(QColor(QStringLiteral("#64748b")));
        const QRectF dateRect(m + contentW * 0.68, m + 9.0, contentW * 0.32, 13.0);
        const QRectF mDateRect = mirrorRect(dateRect, m, contentW, rtl);
        painter->drawText(mDateRect, (rtl ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter,
                          layout.job.generatedAt);

        if (!layout.job.databaseName.isEmpty()) {
            const QRectF dbRect(m + contentW * 0.68, m + 21.0, contentW * 0.32, 12.0);
            const QRectF mDbRect = mirrorRect(dbRect, m, contentW, rtl);
            const QFontMetricsF metaFm(metaFont, painter->device());
            painter->drawText(mDbRect, (rtl ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter,
                              metaFm.elidedText(layout.job.databaseName, Qt::ElideMiddle, mDbRect.width()));
        }

        // Subtitle: Scope + optional filter summary
        QString sub = layout.job.scopeLabel;
        if (!layout.job.filterSummary.isEmpty()) {
            if (!sub.isEmpty())
                sub += QStringLiteral("  ·  ");
            sub += layout.job.filterSummary;
        }
        const QFont subFont = makePaintFont(painter, 8.4, QFont::Medium);
        painter->setFont(subFont);
        painter->setPen(QColor(QStringLiteral("#475569")));
        const QRectF subRect(m, m + 34.0, contentW, 14.0);
        const QFontMetricsF subFm(subFont, painter->device());
        painter->drawText(subRect, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                          subFm.elidedText(sub, Qt::ElideRight, subRect.width()));

        // Subtle divider below header
        painter->setPen(QPen(QColor(QStringLiteral("#cbd5e1")), 0.75));
        painter->drawLine(QPointF(m, m + kFirstPageHeaderHeightPt - 5.0),
                          QPointF(m + contentW, m + kFirstPageHeaderHeightPt - 5.0));
        painter->restore();
    } else {
        // Compact continuation header on pages 2+
        painter->save();
        const QFont hdrFont = makePaintFont(painter, 8.5, QFont::DemiBold);
        painter->setFont(hdrFont);
        painter->setPen(QColor(QStringLiteral("#334155")));
        const QRectF leftRect = mirrorRect(QRectF(m, m, contentW * 0.65, 16.0), m, contentW, rtl);
        painter->drawText(leftRect, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                          layout.job.tableName);

        painter->setFont(makePaintFont(painter, 7.8));
        painter->setPen(QColor(QStringLiteral("#64748b")));
        const QRectF rightRect = mirrorRect(QRectF(m + contentW * 0.65, m, contentW * 0.35, 16.0), m, contentW, rtl);
        painter->drawText(rightRect, (rtl ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter,
                          layout.job.scopeLabel);

        painter->setPen(QPen(QColor(QStringLiteral("#e2e8f0")), 0.65));
        painter->drawLine(QPointF(m, m + kContinuationHeaderHeightPt - 4.0),
                          QPointF(m + contentW, m + kContinuationHeaderHeightPt - 4.0));
        painter->restore();
    }

    // Running page footer
    painter->save();
    const double footerTop = pageH - m - kPageFooterHeightPt + 4.0;
    painter->setPen(QPen(QColor(QStringLiteral("#e2e8f0")), 0.65));
    painter->drawLine(QPointF(m, footerTop), QPointF(m + contentW, footerTop));

    const QFont footFont = makePaintFont(painter, 7.5);
    painter->setFont(footFont);
    painter->setPen(QColor(QStringLiteral("#64748b")));

    const QString brandText = QStringLiteral("aikku-database · ") + layout.job.tableName;
    const QString pageText = Strings::tr("Page %1 of %2")
                                 .arg(QLocale().toString(pageIndex + 1))
                                 .arg(QLocale().toString(std::max(1, layout.pageCount())));

    const QRectF footLeft = mirrorRect(QRectF(m, footerTop + 3.0, contentW * 0.68, 14.0), m, contentW, rtl);
    const QRectF footRight = mirrorRect(QRectF(m + contentW * 0.68, footerTop + 3.0, contentW * 0.32, 14.0), m, contentW, rtl);
    const QFontMetricsF footFm(footFont, painter->device());
    painter->drawText(footLeft, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                      footFm.elidedText(brandText, Qt::ElideRight, footLeft.width()));
    painter->drawText(footRight, (rtl ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter,
                      pageText);
    painter->restore();
}

void drawTablePage(QPainter *painter, const DocumentLayout &layout, int pageIndex) {
    const PageLayout &page = layout.pages.at(pageIndex);
    const double m = layout.marginPt;
    const double contentW = layout.pageSizePt.width() - m * 2.0;
    const bool rtl = layout.job.rightToLeft;
    const QColor accent = printFriendlyAccent(layout.options.accentColor);

    double y = m + (pageIndex == 0 ? kFirstPageHeaderHeightPt : kContinuationHeaderHeightPt);

    // Table header bar
    const QRectF headerBand(m, y, contentW, layout.tableHeaderHeightPt);
    painter->save();
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(QStringLiteral("#f1f5f9")));
    painter->drawRoundedRect(headerBand, 2.5, 2.5);
    painter->setPen(QPen(QColor(QStringLiteral("#cbd5e1")), 0.8));
    painter->drawLine(QPointF(m, headerBand.bottom()), QPointF(m + contentW, headerBand.bottom()));

    const QFont hdrFont = makePaintFont(painter, 7.8, QFont::DemiBold);
    painter->setFont(hdrFont);
    painter->setPen(QColor(QStringLiteral("#334155")));
    const QFontMetricsF hdrFm(hdrFont, painter->device());

    double x = m;
    if (layout.numberColWidthPt > 0.0) {
        const QRectF numRect = mirrorRect(QRectF(x, y, layout.numberColWidthPt, layout.tableHeaderHeightPt), m, contentW, rtl);
        painter->drawText(numRect, Qt::AlignCenter, QStringLiteral("#"));
        x += layout.numberColWidthPt;
    }

    for (int ci = 0; ci < layout.visibleFieldIndices.size(); ++ci) {
        const int fi = layout.visibleFieldIndices.at(ci);
        const PrintField &field = layout.job.fields.at(fi);
        const double colW = layout.columnWidthsPt.at(ci);
        const QRectF colRect = mirrorRect(QRectF(x, y, colW, layout.tableHeaderHeightPt), m, contentW, rtl);
        const QRectF inner = colRect.adjusted(kCellPadX, 0.0, -kCellPadX, 0.0);
        const bool numAlign = isNumericDatatype(field.datatype);
        const int align = Qt::AlignVCenter | (numAlign ? (rtl ? Qt::AlignLeft : Qt::AlignRight)
                                                       : (rtl ? Qt::AlignRight : Qt::AlignLeft));
        painter->drawText(inner, align, hdrFm.elidedText(field.name, Qt::ElideRight, inner.width()));
        x += colW;
    }
    painter->restore();
    y += layout.tableHeaderHeightPt;

    // Empty notice if no records
    if (layout.job.records.isEmpty()) {
        painter->save();
        painter->setFont(makePaintFont(painter, 10.0));
        painter->setPen(QColor(QStringLiteral("#64748b")));
        painter->drawText(QRectF(m, y + 24.0, contentW, 24.0), Qt::AlignCenter,
                          Strings::tr("No records selected to print."));
        painter->restore();
        return;
    }

    // Data rows
    for (int r = 0; r < page.rowIndices.size(); ++r) {
        const int recIdx = page.rowIndices.at(r);
        const double rowH = page.rowHeightsPt.at(r);
        const PrintRecord &rec = layout.job.records.at(recIdx);

        if (r % 2 == 1) {
            painter->fillRect(QRectF(m, y, contentW, rowH), QColor(QStringLiteral("#f8fafc")));
        }

        double cx = m;
        if (layout.numberColWidthPt > 0.0) {
            const QRectF numRect = mirrorRect(QRectF(cx, y, layout.numberColWidthPt, rowH), m, contentW, rtl);
            painter->save();
            painter->setFont(makePaintFont(painter, 7.6, QFont::Normal, true));
            painter->setPen(QColor(QStringLiteral("#64748b")));
            painter->drawText(numRect, Qt::AlignCenter, QString::number(rec.recordIndex));
            painter->restore();
            cx += layout.numberColWidthPt;
        }

        for (int ci = 0; ci < layout.visibleFieldIndices.size(); ++ci) {
            const int fi = layout.visibleFieldIndices.at(ci);
            const double colW = layout.columnWidthsPt.at(ci);
            const QRectF cellRect = mirrorRect(QRectF(cx, y, colW, rowH), m, contentW, rtl);
            if (fi < rec.cells.size()) {
                drawCellContent(painter, rec.cells.at(fi), cellRect,
                                layout.job.blobImages, accent,
                                layout.options.includeImages, rtl);
            }
            cx += colW;
        }

        painter->save();
        painter->setPen(QPen(QColor(QStringLiteral("#e2e8f0")), 0.5));
        painter->drawLine(QPointF(m, y + rowH), QPointF(m + contentW, y + rowH));
        painter->restore();
        y += rowH;
    }

    // Footer aggregation row
    if (page.showFooterRow) {
        const QRectF footBand(m, y, contentW, layout.footerRowHeightPt);
        painter->save();
        painter->fillRect(footBand, QColor(QStringLiteral("#f1f5f9")));
        painter->setPen(QPen(accent, 1.0));
        painter->drawLine(QPointF(m, y), QPointF(m + contentW, y));
        painter->setPen(QPen(QColor(QStringLiteral("#cbd5e1")), 0.75));
        painter->drawLine(QPointF(m, footBand.bottom()), QPointF(m + contentW, footBand.bottom()));

        const QFont fFont = makePaintFont(painter, 7.8, QFont::Bold);
        painter->setFont(fFont);
        painter->setPen(accent);
        const QFontMetricsF fFm(fFont, painter->device());

        double fx = m;
        if (layout.numberColWidthPt > 0.0) {
            const QRectF symRect = mirrorRect(QRectF(fx, y, layout.numberColWidthPt, layout.footerRowHeightPt), m, contentW, rtl);
            painter->drawText(symRect, Qt::AlignCenter, QStringLiteral("∑"));
            fx += layout.numberColWidthPt;
        }

        for (int ci = 0; ci < layout.visibleFieldIndices.size(); ++ci) {
            const int fi = layout.visibleFieldIndices.at(ci);
            const PrintField &field = layout.job.fields.at(fi);
            const double colW = layout.columnWidthsPt.at(ci);
            if (field.hasFooter) {
                const QRectF colRect = mirrorRect(QRectF(fx, y, colW, layout.footerRowHeightPt), m, contentW, rtl);
                const QRectF inner = colRect.adjusted(kCellPadX, 0.0, -kCellPadX, 0.0);
                const bool numAlign = isNumericDatatype(field.datatype);
                const int align = Qt::AlignVCenter | (numAlign ? (rtl ? Qt::AlignLeft : Qt::AlignRight)
                                                               : (rtl ? Qt::AlignRight : Qt::AlignLeft));
                painter->drawText(inner, align, fFm.elidedText(formatFooterText(field), Qt::ElideRight, inner.width()));
            }
            fx += colW;
        }
        painter->restore();
    }
}

void drawSingleCard(QPainter *painter, const DocumentLayout &layout, const CardPlacement &placement) {
    const PrintRecord &rec = layout.job.records.at(placement.recordIdx);
    const QRectF rect = placement.rectPt;
    const bool rtl = layout.job.rightToLeft;
    const QColor accent = printFriendlyAccent(layout.options.accentColor);
    const double headerH = 24.0;
    const double pad = 9.0;

    painter->save();
    // Card background & border
    painter->setPen(QPen(QColor(QStringLiteral("#cbd5e1")), 0.75));
    painter->setBrush(Qt::white);
    painter->drawRoundedRect(rect, 4.0, 4.0);

    // Header band inside card
    QPainterPath headerClip;
    headerClip.addRoundedRect(rect, 4.0, 4.0);
    painter->save();
    painter->setClipPath(headerClip);
    painter->fillRect(QRectF(rect.left(), rect.top(), rect.width(), headerH), QColor(QStringLiteral("#f8fafc")));
    painter->setPen(QPen(QColor(QStringLiteral("#e2e8f0")), 0.6));
    painter->drawLine(QPointF(rect.left(), rect.top() + headerH), QPointF(rect.right(), rect.top() + headerH));
    painter->restore();

    // Find primary title field & optional first status field + image field
    int titleFieldIdx = -1;
    int statusFieldIdx = -1;
    int imageBlobId = 0;
    for (int i = 0; i < layout.job.fields.size() && i < rec.cells.size(); ++i) {
        const QString &dt = layout.job.fields.at(i).datatype;
        if (titleFieldIdx < 0 && dt != QLatin1String("Image") && dt != QLatin1String("Status") && !rec.cells.at(i).rawValue.isEmpty())
            titleFieldIdx = i;
        if (statusFieldIdx < 0 && dt == QLatin1String("Status") && !rec.cells.at(i).rawValue.isEmpty())
            statusFieldIdx = i;
        if (layout.options.includeImages && imageBlobId <= 0 && dt == QLatin1String("Image") &&
            rec.cells.at(i).imageBlobId > 0 && layout.job.blobImages.contains(rec.cells.at(i).imageBlobId))
            imageBlobId = rec.cells.at(i).imageBlobId;
    }

    // Card header: optional #index pill + title + optional status pill
    double hx = rect.left() + pad;
    double hAvail = rect.width() - pad * 2.0;

    if (layout.options.includeRecordNumbers) {
        const QString numStr = QStringLiteral("#%1").arg(rec.recordIndex);
        const QFont numFont = makePaintFont(painter, 7.2, QFont::Bold, true);
        const QFontMetricsF numFm(numFont, painter->device());
        const double pillW = numFm.horizontalAdvance(numStr) + 9.0;
        const QRectF numRect = mirrorRect(QRectF(hx, rect.top() + 5.5, pillW, 13.0), rect.left(), rect.width(), rtl);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#e2e8f0")));
        painter->drawRoundedRect(numRect, 2.5, 2.5);
        painter->setFont(numFont);
        painter->setPen(QColor(QStringLiteral("#475569")));
        painter->drawText(numRect, Qt::AlignCenter, numStr);
        hx += pillW + 6.0;
        hAvail -= pillW + 6.0;
    }

    double statusW = 0.0;
    if (statusFieldIdx >= 0) {
        const PrintCell &sc = rec.cells.at(statusFieldIdx);
        const QFont sFont = makePaintFont(painter, 7.0, QFont::DemiBold);
        const QFontMetricsF sFm(sFont, painter->device());
        statusW = std::min(hAvail * 0.38, sFm.horizontalAdvance(sc.rawValue) + 12.0);
        const QRectF sArea = mirrorRect(
            QRectF(rect.right() - pad - statusW, rect.top() + 2.0, statusW, headerH - 4.0),
            rect.left(), rect.width(), rtl);
        const QColor bg = sc.badgeColor.isEmpty() ? QColor(QStringLiteral("#475569")) : QColor(sc.badgeColor);
        drawPillBadge(painter, sArea, sc.rawValue, bg, Qt::white, QColor(), !rtl);
        hAvail -= statusW + 6.0;
    }

    const QString cardTitle = (titleFieldIdx >= 0)
                                  ? formatCellText(rec.cells.at(titleFieldIdx))
                                  : Strings::tr("Record #%1").arg(rec.recordIndex);
    const QFont tFont = makePaintFont(painter, 9.2, QFont::Bold);
    painter->setFont(tFont);
    painter->setPen(QColor(QStringLiteral("#0f172a")));
    const QFontMetricsF tFm(tFont, painter->device());
    const QRectF tRect = mirrorRect(QRectF(hx, rect.top() + 2.0, std::max(10.0, hAvail), headerH - 4.0),
                                    rect.left(), rect.width(), rtl);
    painter->drawText(tRect, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                      tFm.elidedText(cardTitle, Qt::ElideRight, tRect.width()));

    // Card body
    const double bodyTop = rect.top() + headerH + pad;
    double fieldsLeft = rect.left() + pad;
    double fieldsW = rect.width() - pad * 2.0;

    if (imageBlobId > 0) {
        const QRectF thumbRect = mirrorRect(
            QRectF(fieldsLeft, bodyTop, kCardThumbSizePt, kCardThumbSizePt),
            rect.left(), rect.width(), rtl);
        drawRoundedThumbnail(painter, layout.job.blobImages.value(imageBlobId), thumbRect, 4.0);
        fieldsLeft += kCardThumbSizePt + 10.0;
        fieldsW -= kCardThumbSizePt + 10.0;
    }

    const double labelColW = std::clamp(fieldsW * 0.34, 52.0, 96.0);
    const double valueColW = std::max(48.0, fieldsW - labelColW - 6.0);
    const QFont lblFont = makePaintFont(painter, 7.4, QFont::DemiBold);
    const QFont valFont = makePaintFont(painter, 8.0);
    const QFontMetricsF lblFm(lblFont, painter->device());
    const QFontMetricsF valFm(valFont, painter->device());

    double fy = bodyTop;
    for (int i = 0; i < layout.job.fields.size() && i < rec.cells.size(); ++i) {
        if (i == titleFieldIdx || i == statusFieldIdx)
            continue;
        const PrintField &field = layout.job.fields.at(i);
        if (field.datatype == QLatin1String("Image"))
            continue;
        const PrintCell &cell = rec.cells.at(i);

        double rowH = 14.5;
        if (cell.datatype != QLatin1String("Status") &&
            cell.datatype != QLatin1String("YesNo") &&
            cell.datatype != QLatin1String("Stars") &&
            cell.datatype != QLatin1String("File")) {
            const double textH = measureWrappedTextHeight(formatCellText(cell), valFm, valueColW, 2);
            rowH = std::max(14.5, textH + 3.0);
        }

        const QRectF lRect = mirrorRect(QRectF(fieldsLeft, fy, labelColW, rowH), rect.left(), rect.width(), rtl);
        painter->setFont(lblFont);
        painter->setPen(QColor(QStringLiteral("#64748b")));
        painter->drawText(lRect, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                          lblFm.elidedText(field.name, Qt::ElideRight, lRect.width()));

        const QRectF vRect = mirrorRect(QRectF(fieldsLeft + labelColW + 6.0, fy, valueColW, rowH), rect.left(), rect.width(), rtl);
        // For cards, align values consistently left (or right in RTL) instead of numeric right-align for neat key-value reading.
        if (cell.datatype == QLatin1String("Status") || cell.datatype == QLatin1String("YesNo") ||
            cell.datatype == QLatin1String("Stars") || cell.datatype == QLatin1String("File")) {
            drawCellContent(painter, cell, vRect.adjusted(-kCellPadX, -kCellPadY, kCellPadX, kCellPadY),
                            layout.job.blobImages, accent, layout.options.includeImages, rtl);
        } else {
            const QString txt = formatCellText(cell);
            const bool isEmpty = (txt == QLatin1String("—"));
            const bool isFormula = (cell.datatype == QLatin1String("Formula"));
            painter->setFont(makePaintFont(painter, 8.0, isFormula ? QFont::DemiBold : QFont::Normal));
            painter->setPen(isEmpty ? QColor(QStringLiteral("#94a3b8"))
                                    : (isFormula ? accent : QColor(QStringLiteral("#0f172a"))));
            painter->drawText(vRect, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter | Qt::TextWordWrap,
                              elideToMaxLines(txt, valFm, vRect.width(), 2));
        }

        fy += rowH + 2.0;
    }

    painter->restore();
}

void drawCardsPage(QPainter *painter, const DocumentLayout &layout, int pageIndex) {
    const PageLayout &page = layout.pages.at(pageIndex);
    const double m = layout.marginPt;
    const double contentW = layout.pageSizePt.width() - m * 2.0;
    const bool rtl = layout.job.rightToLeft;
    const QColor accent = printFriendlyAccent(layout.options.accentColor);

    if (layout.job.records.isEmpty()) {
        const double y = m + kFirstPageHeaderHeightPt + 24.0;
        painter->save();
        painter->setFont(makePaintFont(painter, 10.0));
        painter->setPen(QColor(QStringLiteral("#64748b")));
        painter->drawText(QRectF(m, y, contentW, 24.0), Qt::AlignCenter,
                          Strings::tr("No records selected to print."));
        painter->restore();
        return;
    }

    for (const CardPlacement &cp : page.cards)
        drawSingleCard(painter, layout, cp);

    if (page.showSummaryCard && page.summaryCardRectPt.isValid()) {
        const QRectF r = page.summaryCardRectPt;
        painter->save();
        painter->setPen(QPen(accent, 0.9));
        painter->setBrush(QColor(QStringLiteral("#f1f5f9")));
        painter->drawRoundedRect(r, 4.0, 4.0);

        QStringList items;
        for (const PrintField &f : layout.job.fields) {
            if (f.hasFooter)
                items.append(f.name + QStringLiteral(" — ") + formatFooterText(f));
        }

        const QFont sFont = makePaintFont(painter, 8.2, QFont::Bold);
        painter->setFont(sFont);
        painter->setPen(accent);
        const QString summaryLine = QStringLiteral("∑  ") + items.join(QStringLiteral("    ·    "));
        painter->drawText(r.adjusted(10.0, 4.0, -10.0, -4.0),
                          (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter | Qt::TextWordWrap,
                          summaryLine);
        painter->restore();
    }
}

} // namespace

PaperSize defaultPaperSizeForLocale() {
    const QLocale loc;
    if (loc.territory() == QLocale::UnitedStates ||
        loc.territory() == QLocale::Canada ||
        loc.territory() == QLocale::Mexico) {
        return PaperSize::Letter;
    }
    return PaperSize::A4;
}

QSizeF resolvePageSizePt(const PrintOptions &options, bool landscape) {
    if (options.customPageSizePt.isValid() && options.customPageSizePt.width() > 100.0 && options.customPageSizePt.height() > 100.0) {
        return options.customPageSizePt;
    }
    const double w = (options.paperSize == PaperSize::Letter) ? kLetterWidthPt : kA4WidthPt;
    const double h = (options.paperSize == PaperSize::Letter) ? kLetterHeightPt : kA4HeightPt;
    return landscape ? QSizeF(h, w) : QSizeF(w, h);
}

bool resolveLandscape(const PrintJob &job, const PrintOptions &options) {
    if (options.orientation == Orientation::Landscape)
        return true;
    if (options.orientation == Orientation::Portrait)
        return false;

    // Auto: use Landscape for wide tables (many columns or wide estimated total width).
    if (options.layoutMode == LayoutMode::Table) {
        int visibleCols = 0;
        int totalPx = 0;
        for (const PrintField &f : job.fields) {
            if (f.datatype == QLatin1String("Image") && !options.includeImages)
                continue;
            ++visibleCols;
            totalPx += std::max(80, f.contentWidth);
        }
        return visibleCols >= 6 || totalPx > 760;
    }
    return false;
}

QString formatCellText(const PrintCell &cell) {
    if (cell.datatype == QLatin1String("Image"))
        return QStringLiteral("—");
    if (cell.datatype == QLatin1String("File"))
        return cell.fileName.isEmpty() ? QStringLiteral("—") : cell.fileName;
    if (cell.rawValue.isEmpty())
        return QStringLiteral("—");
    if (cell.datatype == QLatin1String("YesNo"))
        return cell.rawValue == QLatin1String("true") ? Strings::tr("Yes") : Strings::tr("No");
    if (cell.datatype == QLatin1String("Euros") && cell.isNumeric)
        return QLocale().toString(cell.numericValue, 'f', 2) + QStringLiteral(" €");
    if ((cell.datatype == QLatin1String("Number") || cell.datatype == QLatin1String("Formula")) && cell.isNumeric) {
        const int dec = cell.rawValue.contains(QLatin1Char('.')) ? 2 : 0;
        return QLocale().toString(cell.numericValue, 'f', dec);
    }
    if (cell.datatype == QLatin1String("Stars"))
        return starsString(cell.numericValue);
    return cell.rawValue;
}

QString formatFooterText(const PrintField &field) {
    if (!field.hasFooter)
        return {};
    const QString opLabel = (field.operation == QLatin1String("Average")) ? Strings::tr("Avg") : Strings::tr("Sum");
    const int dec = (field.datatype == QLatin1String("Euros") || field.operation == QLatin1String("Average")) ? 2 : 0;
    QString formatted = QLocale().toString(field.footerValue, 'f', dec);
    if (field.datatype == QLatin1String("Euros"))
        formatted += QStringLiteral(" €");
    return opLabel + QStringLiteral(": ") + formatted;
}

DocumentLayout paginate(const PrintJob &job, const PrintOptions &options) {
    DocumentLayout layout;
    layout.job = job;
    layout.options = options;
    layout.effectiveLandscape = resolveLandscape(job, options);
    layout.pageSizePt = resolvePageSizePt(options, layout.effectiveLandscape);
    layout.marginPt = kMarginPt;
    layout.tableHeaderHeightPt = kTableHeaderHeightPt;
    layout.footerRowHeightPt = kTableFooterHeightPt;

    const double pageW = layout.pageSizePt.width();
    const double pageH = layout.pageSizePt.height();
    const double contentW = pageW - layout.marginPt * 2.0;

    auto pageBodyTop = [&](int pageIdx) {
        return layout.marginPt + (pageIdx == 0 ? kFirstPageHeaderHeightPt : kContinuationHeaderHeightPt);
    };
    const double pageBodyBottom = pageH - layout.marginPt - kPageFooterHeightPt;

    if (options.layoutMode == LayoutMode::Table) {
        // Choose visible fields (hide Image columns when includeImages is false).
        bool hasVisibleImageCol = false;
        for (int i = 0; i < job.fields.size(); ++i) {
            if (job.fields.at(i).datatype == QLatin1String("Image") && !options.includeImages)
                continue;
            if (job.fields.at(i).datatype == QLatin1String("Image"))
                hasVisibleImageCol = true;
            layout.visibleFieldIndices.append(i);
        }

        layout.numberColWidthPt = options.includeRecordNumbers ? 28.0 : 0.0;
        const double availColsW = std::max(60.0, contentW - layout.numberColWidthPt);

        // Compute proportional weights per column so narrow types stay compact and text gets room.
        const int colCount = layout.visibleFieldIndices.size();
        layout.columnWidthsPt.resize(colCount);
        if (colCount > 0) {
            QList<double> weights(colCount, 1.0);
            double weightSum = 0.0;
            for (int ci = 0; ci < colCount; ++ci) {
                const PrintField &f = job.fields.at(layout.visibleFieldIndices.at(ci));
                double w = std::clamp(static_cast<double>(f.contentWidth), 72.0, 260.0);
                if (f.datatype == QLatin1String("Image"))
                    w = 48.0;
                else if (f.datatype == QLatin1String("YesNo"))
                    w = std::clamp(w, 52.0, 74.0);
                else if (f.datatype == QLatin1String("Stars"))
                    w = 72.0;
                else if (f.datatype == QLatin1String("Date"))
                    w = std::clamp(w, 78.0, 100.0);
                weights[ci] = w;
                weightSum += w;
            }
            const double minColW = std::min(36.0, availColsW / colCount);
            double allocated = 0.0;
            for (int ci = 0; ci < colCount; ++ci) {
                const double w = std::max(minColW, availColsW * (weights[ci] / std::max(1.0, weightSum)));
                layout.columnWidthsPt[ci] = w;
                allocated += w;
            }
            // Normalize exact sum to availColsW.
            if (allocated > 0.0) {
                const double scale = availColsW / allocated;
                for (int ci = 0; ci < colCount; ++ci)
                    layout.columnWidthsPt[ci] *= scale;
            }
        }

        const QFontMetricsF cellFm = metricFm(8.2);
        const double minRowH = hasVisibleImageCol ? (kThumbSizePt + kCellPadY * 2.0) : 21.0;

        PageLayout currentPage;
        double y = pageBodyTop(0) + layout.tableHeaderHeightPt;

        for (int r = 0; r < job.records.size(); ++r) {
            const PrintRecord &rec = job.records.at(r);
            double rowH = minRowH;
            for (int ci = 0; ci < colCount; ++ci) {
                const int fi = layout.visibleFieldIndices.at(ci);
                if (fi >= rec.cells.size())
                    continue;
                const PrintCell &cell = rec.cells.at(fi);
                if (cell.datatype == QLatin1String("Image") ||
                    cell.datatype == QLatin1String("Status") ||
                    cell.datatype == QLatin1String("YesNo") ||
                    cell.datatype == QLatin1String("Stars") ||
                    cell.datatype == QLatin1String("File")) {
                    continue;
                }
                const double innerW = std::max(12.0, layout.columnWidthsPt.at(ci) - kCellPadX * 2.0);
                const double textH = measureWrappedTextHeight(formatCellText(cell), cellFm, innerW, 3);
                rowH = std::max(rowH, textH + kCellPadY * 2.0);
            }

            if (!currentPage.rowIndices.isEmpty() && y + rowH > pageBodyBottom) {
                layout.pages.append(currentPage);
                currentPage = PageLayout{};
                y = pageBodyTop(layout.pages.size()) + layout.tableHeaderHeightPt;
            }

            currentPage.rowIndices.append(r);
            currentPage.rowHeightsPt.append(rowH);
            y += rowH;
        }

        const bool wantFooter = options.includeFooter && job.hasFooterRow && !job.records.isEmpty();
        if (wantFooter) {
            if (!currentPage.rowIndices.isEmpty() && y + layout.footerRowHeightPt > pageBodyBottom) {
                layout.pages.append(currentPage);
                currentPage = PageLayout{};
            }
            currentPage.showFooterRow = true;
        }

        layout.pages.append(currentPage);
    } else {
        // Cards mode: 2 columns when comfortable, 1 column for very dense tables.
        const int colCount = (layout.effectiveLandscape || job.fields.size() <= 9) ? 2 : 1;
        const double colGap = 12.0;
        const double rowGap = 10.0;
        const double cardW = (contentW - colGap * (colCount - 1)) / colCount;

        PageLayout currentPage;
        double y = pageBodyTop(0);
        int col = 0;
        double rowMaxH = 0.0;

        for (int r = 0; r < job.records.size(); ++r) {
            const double cardH = computeCardHeightPt(job, options, r, cardW);

            // If starting a new visual row and it doesn't fit on this page, advance page.
            if (col == 0 && !currentPage.cards.isEmpty() && y + cardH > pageBodyBottom) {
                layout.pages.append(currentPage);
                currentPage = PageLayout{};
                y = pageBodyTop(layout.pages.size());
                rowMaxH = 0.0;
            } else if (col > 0 && y + cardH > pageBodyBottom) {
                // Second column card is taller than remaining space; move to next page.
                layout.pages.append(currentPage);
                currentPage = PageLayout{};
                y = pageBodyTop(layout.pages.size());
                col = 0;
                rowMaxH = 0.0;
            }

            const double rawX = layout.marginPt + col * (cardW + colGap);
            const QRectF cardRect = mirrorRect(QRectF(rawX, y, cardW, cardH), layout.marginPt, contentW, job.rightToLeft);
            currentPage.cards.append(CardPlacement{r, cardRect});
            rowMaxH = std::max(rowMaxH, cardH);

            ++col;
            if (col >= colCount) {
                col = 0;
                y += rowMaxH + rowGap;
                rowMaxH = 0.0;
            }
        }

        if (col > 0)
            y += rowMaxH + rowGap;

        const bool wantFooter = options.includeFooter && job.hasFooterRow && !job.records.isEmpty();
        if (wantFooter) {
            const double summaryH = 30.0;
            if (!currentPage.cards.isEmpty() && y + summaryH > pageBodyBottom) {
                layout.pages.append(currentPage);
                currentPage = PageLayout{};
                y = pageBodyTop(layout.pages.size());
            }
            currentPage.showSummaryCard = true;
            currentPage.summaryCardRectPt = QRectF(layout.marginPt, y, contentW, summaryH);
        }

        layout.pages.append(currentPage);
    }

    if (layout.pages.isEmpty())
        layout.pages.append(PageLayout{});

    return layout;
}

void paintPage(QPainter *painter, const DocumentLayout &layout, int pageIndex, const QRectF &targetRect) {
    if (!painter || layout.pages.isEmpty() || targetRect.width() <= 1.0 || targetRect.height() <= 1.0)
        return;

    const int safePage = std::clamp(pageIndex, 0, layout.pageCount() - 1);
    const QSizeF pagePt = layout.pageSizePt;
    if (pagePt.width() <= 1.0 || pagePt.height() <= 1.0)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    // Paint clean white paper sheet over targetRect.
    painter->fillRect(targetRect, Qt::white);

    // Map typographic points (0..pagePt.width, 0..pagePt.height) cleanly to targetRect.
    const double sx = targetRect.width() / pagePt.width();
    const double sy = targetRect.height() / pagePt.height();
    painter->translate(targetRect.topLeft());
    painter->scale(sx, sy);

    drawHeaderAndFooter(painter, layout, safePage);
    if (layout.options.layoutMode == LayoutMode::Table)
        drawTablePage(painter, layout, safePage);
    else
        drawCardsPage(painter, layout, safePage);

    painter->restore();
}

bool renderToPdf(const PrintJob &job, const PrintOptions &options, const QString &filePath, QString *errorOut) {
    const DocumentLayout layout = paginate(job, options);

    const QFileInfo fi(filePath);
    if (!fi.absolutePath().isEmpty())
        QDir().mkpath(fi.absolutePath());

    QSaveFile saveFile(filePath);
    saveFile.setDirectWriteFallback(false);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        if (errorOut)
            *errorOut = saveFile.errorString();
        return false;
    }

    QPdfWriter writer(&saveFile);
    writer.setCreator(QStringLiteral("aikku-database"));
    writer.setTitle(job.tableName);
    constexpr int kPdfDpi = 300;
    writer.setResolution(kPdfDpi);

    const QSizeF pagePt = layout.pageSizePt;
    const QPageSize pageSize(pagePt, QPageSize::Point, QString(), QPageSize::ExactMatch);
    QPageLayout pageLayout(pageSize, QPageLayout::Portrait, QMarginsF(0, 0, 0, 0));
    writer.setPageLayout(pageLayout);

    QPainter painter;
    if (!painter.begin(&writer)) {
        saveFile.cancelWriting();
        if (errorOut)
            *errorOut = Strings::tr("Could not initialize PDF renderer.");
        return false;
    }

    const QRectF targetRect(0.0, 0.0,
                            pagePt.width() * kPdfDpi / 72.0,
                            pagePt.height() * kPdfDpi / 72.0);

    for (int p = 0; p < layout.pageCount(); ++p) {
        if (p > 0)
            writer.newPage();
        paintPage(&painter, layout, p, targetRect);
    }

    painter.end();

    if (!saveFile.commit()) {
        if (errorOut)
            *errorOut = saveFile.errorString();
        return false;
    }
    return true;
}

} // namespace RecordPrinter
