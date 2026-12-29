#include "printpreviewitem.h"

#include <QPainter>
#include <QQmlEngine>
#include <algorithm>

#include "backend.h"

PrintPreviewItem::PrintPreviewItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setMipmap(true);
    setOpaquePainting(true);
    m_paperSize = (RecordPrinter::defaultPaperSizeForLocale() == RecordPrinter::PaperSize::Letter)
                      ? QStringLiteral("letter")
                      : QStringLiteral("a4");
}

void PrintPreviewItem::registerQmlType() {
    static bool registered = false;
    if (!registered) {
        qmlRegisterType<PrintPreviewItem>("Aikku", 1, 0, "PrintPreviewItem");
        registered = true;
    }
}

void PrintPreviewItem::setSourceBackend(Backend *backend) {
    if (m_backend == backend)
        return;
    if (m_backend)
        disconnect(m_backend, nullptr, this, nullptr);
    m_backend = backend;
    if (m_backend) {
        connect(m_backend, &Backend::recordsChanged, this, &PrintPreviewItem::refresh);
        connect(m_backend, &Backend::fieldsChanged, this, &PrintPreviewItem::refresh);
        connect(m_backend, &Backend::currentTableChanged, this, &PrintPreviewItem::refresh);
        connect(m_backend, &Backend::checkedRecordsChanged, this, &PrintPreviewItem::refresh);
        connect(m_backend, &Backend::selectedRowIndexChanged, this, &PrintPreviewItem::refresh);
    }
    emit sourceBackendChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setScope(const QString &scope) {
    if (m_scope == scope)
        return;
    m_scope = scope;
    emit optionsChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setLayoutMode(const QString &mode) {
    if (m_layoutMode == mode)
        return;
    m_layoutMode = mode;
    emit optionsChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setOrientation(const QString &orientation) {
    if (m_orientation == orientation)
        return;
    m_orientation = orientation;
    emit optionsChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setPaperSize(const QString &paperSize) {
    if (m_paperSize == paperSize)
        return;
    m_paperSize = paperSize;
    emit optionsChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setIncludeImages(bool include) {
    if (m_includeImages == include)
        return;
    m_includeImages = include;
    emit optionsChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setIncludeFooter(bool include) {
    if (m_includeFooter == include)
        return;
    m_includeFooter = include;
    emit optionsChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setIncludeRecordNumbers(bool include) {
    if (m_includeRecordNumbers == include)
        return;
    m_includeRecordNumbers = include;
    emit optionsChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setAccentColor(const QColor &color) {
    if (m_accentColor == color)
        return;
    m_accentColor = color;
    emit optionsChanged();
    if (m_active) {
        m_layout.options.accentColor = m_accentColor;
        update();
    }
}

void PrintPreviewItem::setLanguage(const QString &language) {
    if (m_language == language)
        return;
    m_language = language;
    emit optionsChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::setCurrentPage(int page) {
    const int maxPage = std::max(0, m_layout.pageCount() - 1);
    const int clamped = std::clamp(page, 0, maxPage);
    if (m_currentPage == clamped)
        return;
    m_currentPage = clamped;
    emit currentPageChanged();
    update();
}

double PrintPreviewItem::pageAspectRatio() const {
    if (m_layout.pageSizePt.width() > 1.0 && m_layout.pageSizePt.height() > 1.0)
        return m_layout.pageSizePt.width() / m_layout.pageSizePt.height();
    return 595.28 / 841.89;
}

void PrintPreviewItem::setActive(bool active) {
    if (m_active == active)
        return;
    m_active = active;
    emit activeChanged();
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::refresh() {
    if (m_active)
        rebuildLayout();
}

void PrintPreviewItem::rebuildLayout() {
    if (!m_backend)
        return;

    const RecordPrinter::PrintOptions opts = Backend::makePrintOptions(
        m_layoutMode, m_orientation, m_paperSize,
        m_includeImages, m_includeFooter, m_includeRecordNumbers, m_accentColor);
    const RecordPrinter::PrintJob job = m_backend->buildPrintJob(m_scope, opts.includeImages);
    m_layout = RecordPrinter::paginate(job, opts);

    const int maxPage = std::max(0, m_layout.pageCount() - 1);
    if (m_currentPage > maxPage) {
        m_currentPage = maxPage;
        emit currentPageChanged();
    }

    emit layoutChanged();
    update();
}

void PrintPreviewItem::paint(QPainter *painter) {
    if (!painter)
        return;
    const QRectF bounds(0.0, 0.0, width(), height());
    if (bounds.width() <= 1.0 || bounds.height() <= 1.0)
        return;
    if (m_layout.pages.isEmpty()) {
        painter->fillRect(bounds, Qt::white);
        return;
    }
    RecordPrinter::paintPage(painter, m_layout, m_currentPage, bounds);
}
