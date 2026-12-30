#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "blobimageprovider.h"
#include "dbcrypto.h"
#include "filepicker.h"
#include "printpreviewitem.h"
#include "printservice.h"
#include "recordprinter.h"
#include "sqlassistant.h"
#include "theme.h"
#include "translator.h"

class FakeFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit FakeFilePicker(QObject *parent = nullptr) : FilePicker(parent) {}

    QUrl nextCsvOpenUrl;
    QUrl nextCsvExportUrl;
    QUrl nextDbOpenUrl;
    QUrl nextImageOpenUrl;
    QUrl nextAttachmentOpenUrl;
    QUrl nextAttachmentSaveUrl;
    QUrl nextPdfSaveUrl;
    QUrl nextModelOpenUrl;

    void openCsv() override {
        if (nextCsvOpenUrl.isValid())
            emit csvOpenSelected(nextCsvOpenUrl);
    }
    void exportCsv(const QUrl &suggestedUrl) override {
        emit csvExportSelected(nextCsvExportUrl.isValid() ? nextCsvExportUrl : suggestedUrl);
    }
    void openDatabase() override {
        if (nextDbOpenUrl.isValid())
            emit databaseOpenSelected(nextDbOpenUrl);
    }
    void openImage() override {
        if (nextImageOpenUrl.isValid())
            emit imageOpenSelected(nextImageOpenUrl);
    }
    void openAttachment() override {
        if (nextAttachmentOpenUrl.isValid())
            emit attachmentOpenSelected(nextAttachmentOpenUrl);
    }
    void saveAttachment(const QUrl &suggestedUrl) override {
        emit attachmentSaveSelected(nextAttachmentSaveUrl.isValid() ? nextAttachmentSaveUrl : suggestedUrl);
    }
    void savePdf(const QUrl &suggestedUrl) override {
        emit pdfSaveSelected(nextPdfSaveUrl.isValid() ? nextPdfSaveUrl : suggestedUrl);
    }
    void openModel() override {
        if (nextModelOpenUrl.isValid())
            emit modelOpenSelected(nextModelOpenUrl);
    }
};

class FakePrintService : public PrintService {
    Q_OBJECT

public:
    explicit FakePrintService(QObject *parent = nullptr) : PrintService(parent) {}

    int callCount = 0;
    QString lastTitle;
    RecordPrinter::PrintJob lastJob;
    RecordPrinter::PrintOptions lastOptions;

    void printDocument(const QString &title,
                       const RecordPrinter::PrintJob &job,
                       const RecordPrinter::PrintOptions &options) override {
        ++callCount;
        lastTitle = title;
        lastJob = job;
        lastOptions = options;
        emit printSucceeded(title);
    }
};

class AikkuTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QQuickStyle::setStyle("Material");
        PrintPreviewItem::registerQmlType();
    }

    void primaryActionCounts() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("test.sqlite"));
        QCOMPARE(backend.count(), 0);
        backend.primaryAction();
        QCOMPARE(backend.count(), 1);
    }

    void tableAndFieldCrud() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("test.sqlite"));

        const int tId = backend.createTable("Clients", true);
        QVERIFY(tId > 0);
        QCOMPARE(backend.tableCount(), 1);
        QCOMPARE(backend.currentTableName(), QString("Clients"));

        // Invalid Status field without colon is rejected.
        QCOMPARE(backend.addField("State", "Status", "Open, Closed"), 0);
        QVERIFY(!backend.errorMessage().isEmpty());

        const int fName = backend.addField("Name", "Text", "", true, false);
        const int fState = backend.addField("State", "Status", "Active:green, Prospect:blue", false, true);
        const int fRevenue = backend.addField("Revenue", "Euros", "", false, false, "Sum");
        QVERIFY(fName > 0 && fState > 0 && fRevenue > 0);
        QCOMPARE(backend.fieldCount(), 3);

        // Reorder field 3 up.
        QVERIFY(backend.moveField(fRevenue, -1));
        QCOMPARE(backend.fields().at(1).toMap().value("id").toInt(), fRevenue);

        // Rename table.
        QVERIFY(backend.updateTable(tId, "Partners", false));
        QCOMPARE(backend.currentTableName(), QString("Partners"));
        QCOMPARE(backend.currentTableLifo(), false);

        // Add records to Partners table.
        QVariantMap p1;
        p1.insert(QString::number(fName), "Acme Corp");
        QCOMPARE(backend.saveRecord(0, p1), 1);
        QVariantMap p2;
        p2.insert(QString::number(fName), "Beta Studio");
        QCOMPARE(backend.saveRecord(0, p2), 2);

        // Create an Orders table with a Relation attribute pointing to Partners:Name.
        const int ordersId = backend.createTable("Orders", true);
        QVERIFY(ordersId > 0);
        // Invalid relation to non-existent table fails.
        QCOMPARE(backend.addField("Client", "Relation", "MissingTable"), 0);
        QVERIFY(!backend.errorMessage().isEmpty());

        const int fClientRel = backend.addField("Client", "Relation", "Partners:Name", true, true);
        QVERIFY(fClientRel > 0);
        const QStringList relChoices = backend.fieldDetails(fClientRel).value("choices").toStringList();
        QCOMPARE(relChoices, (QStringList{"Acme Corp", "Beta Studio"}));

        QVariantMap order1;
        order1.insert(QString::number(fClientRel), "Acme Corp");
        QCOMPARE(backend.saveRecord(0, order1), 1);
        QCOMPARE(backend.recordValues(1).value(QString::number(fClientRel)).toString(), QString("Acme Corp"));
    }

    void recordsFormulasFiltersSortingAndAggregations() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("test.sqlite"));

        QVERIFY(backend.createTable("Orders", true) > 0);
        const int fItem = backend.addField("Item", "Text", "", true, false);
        const int fStatus = backend.addField("Status", "Status", "Paid:green, Pending:yellow", false, true);
        const int fQty = backend.addField("Qty", "Number", "", true, false, "Sum");
        const int fPrice = backend.addField("Price", "Euros", "", true, false, "Average");
        const int fTotal = backend.addField("Total", "Formula", "[Qty] * [Price]", false, false, "Sum");
        const int fDate = backend.addField("Order Date", "Date", "", false, true);

        // Missing required field fails.
        QVariantMap badRow;
        badRow.insert(QString::number(fStatus), "Paid");
        QCOMPARE(backend.saveRecord(0, badRow), 0);
        QVERIFY(!backend.errorMessage().isEmpty());

        QVariantMap row1;
        row1.insert(QString::number(fItem), "Desk");
        row1.insert(QString::number(fStatus), "Paid");
        row1.insert(QString::number(fQty), "2");
        row1.insert(QString::number(fPrice), "250");
        row1.insert(QString::number(fDate), "2026-11-01");
        const int r1 = backend.saveRecord(0, row1);
        QCOMPARE(r1, 1);

        QVariantMap row2;
        row2.insert(QString::number(fItem), "Chair");
        row2.insert(QString::number(fStatus), "Pending");
        row2.insert(QString::number(fQty), "4");
        row2.insert(QString::number(fPrice), "125");
        row2.insert(QString::number(fDate), "2026-11-15");
        const int r2 = backend.saveRecord(0, row2);
        QCOMPARE(r2, 2);

        QCOMPARE(backend.recordCount(), 2);
        QVERIFY(backend.hasFooterRow());

        // Check formula evaluation (2 * 250 = 500, 4 * 125 = 500 -> Total Sum = 1000).
        const QVariantMap totalField = backend.fieldDetails(fTotal);
        QCOMPARE(totalField.value("footerValue").toDouble(), 1000.0);

        // Filter by Status = Paid.
        backend.setFieldFilter(fStatus, "Paid");
        QCOMPARE(backend.recordCount(), 1);
        QCOMPARE(backend.fieldDetails(fTotal).value("footerValue").toDouble(), 500.0);
        backend.clearFilters();
        QCOMPARE(backend.recordCount(), 2);

        // Date range filter.
        backend.setDateFilter(fDate, "2026-11-10", "2026-11-20");
        QCOMPARE(backend.recordCount(), 1);
        backend.clearFilters();

        // Search filter.
        backend.setSearchText("desk");
        QCOMPARE(backend.recordCount(), 1);
        backend.clearFilters();

        // Sort by Qty ascending / descending.
        backend.toggleSort(fQty);
        QCOMPARE(backend.records().first().toMap().value("recordIndex").toInt(), r1);
        backend.toggleSort(fQty);
        QCOMPARE(backend.records().first().toMap().value("recordIndex").toInt(), r2);
    }

    void csvImportAutoDetectionAndExport() {
        QTemporaryDir dir;
        const QString csvIn = dir.filePath("Contacts.csv");
        write(csvIn,
              "FullName,Visits,LastSeen,Subscribed\n"
              "Alice Martin,12,2026-10-05,true\n"
              "Bob Dupont,4,2026-11-12,non\n");

        FakeFilePicker picker;
        picker.nextCsvOpenUrl = QUrl::fromLocalFile(csvIn);
        const QString csvOut = dir.filePath("Exported.csv");
        picker.nextCsvExportUrl = QUrl::fromLocalFile(csvOut);

        Backend backend(dir.filePath("test.sqlite"), &picker);
        backend.importCsvDialog(0);

        QCOMPARE(backend.tableCount(), 1);
        QCOMPARE(backend.currentTableName(), QString("Contacts"));
        QCOMPARE(backend.fieldCount(), 4);
        QCOMPARE(backend.fields().at(0).toMap().value("datatype").toString(), QString("Text"));
        QCOMPARE(backend.fields().at(1).toMap().value("datatype").toString(), QString("Number"));
        QCOMPARE(backend.fields().at(2).toMap().value("datatype").toString(), QString("Date"));
        QCOMPARE(backend.fields().at(3).toMap().value("datatype").toString(), QString("YesNo"));
        QCOMPARE(backend.recordCount(), 2);

        backend.exportCsvDialog();
        QVERIFY(QFile::exists(csvOut));
        QFile exported(csvOut);
        QVERIFY(exported.open(QIODevice::ReadOnly));
        const QString outText = QString::fromUtf8(exported.readAll());
        QVERIFY(outText.contains("FullName,Visits,LastSeen,Subscribed"));
        QVERIFY(outText.contains("Alice Martin,12,2026-10-05,true"));
    }

    void undoAndRedo() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("test.sqlite"));

        backend.createTable("Tasks", true);
        const int fTitle = backend.addField("Title", "Text", "", true);
        QVariantMap vals;
        vals.insert(QString::number(fTitle), "Ship release");
        backend.saveRecord(0, vals);
        QCOMPARE(backend.recordCount(), 1);
        QVERIFY(backend.canUndo());

        backend.undo();
        QCOMPARE(backend.recordCount(), 0);
        QVERIFY(backend.canRedo());

        backend.redo();
        QCOMPARE(backend.recordCount(), 1);
    }

    void imageFieldBlobsAndProvider() {
        QTemporaryDir dir;
        const QString smallPngPath = dir.filePath("badge.png");
        QImage smallImg(120, 80, QImage::Format_ARGB32);
        smallImg.fill(QColor(20, 140, 220, 200));
        QVERIFY(smallImg.save(smallPngPath, "PNG"));

        const QString bigJpgPath = dir.filePath("banner.jpg");
        QImage bigImg(2400, 1200, QImage::Format_RGB32);
        bigImg.fill(QColor(220, 120, 40));
        QVERIFY(bigImg.save(bigJpgPath, "JPEG", 90));

        FakeFilePicker picker;
        picker.nextImageOpenUrl = QUrl::fromLocalFile(smallPngPath);

        Backend backend(dir.filePath("images.sqlite"), &picker);
        QVERIFY(backend.createTable("Catalog", true) > 0);
        const int fTitle = backend.addField("Title", "Text", "", true, false);
        const int fPhoto = backend.addField("Photo", "Image", "", false, true);
        QVERIFY(fTitle > 0 && fPhoto > 0);

        // Pick image via portal picker interface.
        QSignalSpy spy(&backend, &Backend::imagePicked);
        backend.pickImageDialog(fPhoto);
        QCOMPARE(spy.count(), 1);
        const int pickedFieldId = spy.at(0).at(0).toInt();
        const QString blobRef = spy.at(0).at(1).toString();
        QCOMPARE(pickedFieldId, fPhoto);
        QVERIFY(blobRef.startsWith("blob:"));

        // Verify stored blob metadata & image provider loading.
        const QVariantMap info = backend.blobInfo(blobRef);
        QCOMPARE(info.value("filename").toString(), QString("badge.png"));
        QCOMPARE(info.value("mimeType").toString(), QString("image/png"));
        QCOMPARE(info.value("width").toInt(), 120);
        QCOMPARE(info.value("height").toInt(), 80);
        QVERIFY(info.value("url").toString().startsWith("image://aikku/"));

        // Save record and check cell metadata.
        QVariantMap row1;
        row1.insert(QString::number(fTitle), "Blue Widget");
        row1.insert(QString::number(fPhoto), blobRef);
        QCOMPARE(backend.saveRecord(0, row1), 1);
        QCOMPARE(backend.recordCount(), 1);

        const QVariantList cells = backend.records().first().toMap().value("cells").toList();
        QCOMPARE(cells.size(), 2);
        const QVariantMap photoCell = cells.at(1).toMap();
        QCOMPARE(photoCell.value("imageName").toString(), QString("badge.png"));
        QCOMPARE(photoCell.value("imageWidth").toInt(), 120);
        QCOMPARE(photoCell.value("imageHeight").toInt(), 80);
        QVERIFY(photoCell.value("imageUrl").toString().startsWith("image://aikku/"));

        // Search matches filename, NOT internal "blob:" prefix.
        backend.setSearchText("badge.png");
        QCOMPARE(backend.recordCount(), 1);
        backend.setSearchText("blob:");
        QCOMPARE(backend.recordCount(), 0);
        backend.clearFilters();
        QCOMPARE(backend.recordCount(), 1);

        // CSV export writes filename rather than "blob:<id>".
        const QString csvOut = dir.filePath("catalog.csv");
        QVERIFY(backend.exportCsvFile(csvOut));
        QFile csvFile(csvOut);
        QVERIFY(csvFile.open(QIODevice::ReadOnly));
        const QString csvText = QString::fromUtf8(csvFile.readAll());
        QVERIFY(csvText.contains("Blue Widget,badge.png"));
        QVERIFY(!csvText.contains("blob:"));

        // Undo & redo preserve the embedded blob.
        QVERIFY(backend.deleteRecord(1));
        QCOMPARE(backend.recordCount(), 0);
        backend.undo();
        QCOMPARE(backend.recordCount(), 1);
        QCOMPARE(backend.recordValues(1).value(QString::number(fPhoto)).toString(), blobRef);

        // Oversized image is automatically scaled down to <= 1600px.
        const QString bigRef = backend.importImageFile(bigJpgPath);
        QVERIFY(bigRef.startsWith("blob:"));
        const QVariantMap bigInfo = backend.blobInfo(bigRef);
        QCOMPARE(bigInfo.value("width").toInt(), 1600);
        QCOMPARE(bigInfo.value("height").toInt(), 800);
        QCOMPARE(bigInfo.value("mimeType").toString(), QString("image/jpeg"));

        // BlobImageProvider serves both full-resolution and scaled thumbnails, and read-only loader works.
        BlobImageProvider provider(&backend);
        QSize origSize;
        const int bigBlobId = Backend::parseBlobId(bigRef);
        const QImage fullLoaded = provider.requestImage(QString("1/%1").arg(bigBlobId), &origSize, QSize());
        QVERIFY(!fullLoaded.isNull());
        QCOMPARE(origSize, QSize(1600, 800));
        QCOMPARE(fullLoaded.size(), QSize(1600, 800));

        QSize thumbOrigSize;
        const QImage thumbLoaded = provider.requestImage(QString("1/%1").arg(bigBlobId), &thumbOrigSize, QSize(80, 80));
        QVERIFY(!thumbLoaded.isNull());
        QCOMPARE(thumbOrigSize, QSize(1600, 800));
        QCOMPARE(thumbLoaded.size(), QSize(160, 80));

        const QImage roLoaded = Backend::loadBlobImageFromFile(backend.threadSafeDatabasePath(), bigBlobId);
        QVERIFY(!roLoaded.isNull());
        QCOMPARE(roLoaded.size(), QSize(1600, 800));
    }

    void fileFieldAttachments() {
        QTemporaryDir dir;
        const QString pdfPath = dir.filePath("contract-2026.pdf");
        const QByteArray pdfBytes("%PDF-1.4\n1 0 obj\n<< /Type /Catalog >>\nendobj\n%%EOF\n");
        write(pdfPath, pdfBytes);

        const QString notePath = dir.filePath("notes.txt");
        const QByteArray noteBytes("Quarterly notes and checklist.\n");
        write(notePath, noteBytes);

        const QString savedOutPath = dir.filePath("saved-copy.pdf");

        FakeFilePicker picker;
        picker.nextAttachmentOpenUrl = QUrl::fromLocalFile(pdfPath);
        picker.nextAttachmentSaveUrl = QUrl::fromLocalFile(savedOutPath);

        Backend backend(dir.filePath("files.sqlite"), &picker);
        QVERIFY(backend.createTable("Docs", true) > 0);
        const int fTitle = backend.addField("Title", "Text", "", true, false);
        const int fDoc = backend.addField("Document", "File", "", false, true);
        QVERIFY(fTitle > 0 && fDoc > 0);

        // Pick attachment via portal picker.
        QSignalSpy spy(&backend, &Backend::filePicked);
        backend.pickFileDialog(fDoc);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toInt(), fDoc);
        const QString blobRef = spy.at(0).at(1).toString();
        QVERIFY(blobRef.startsWith("blob:"));

        // Inspect blob metadata.
        const QVariantMap info = backend.blobInfo(blobRef);
        QCOMPARE(info.value("filename").toString(), QString("contract-2026.pdf"));
        QCOMPARE(info.value("extension").toString(), QString("PDF"));
        QCOMPARE(info.value("sizeBytes").toLongLong(), qint64(pdfBytes.size()));
        QVERIFY(!info.value("sizeLabel").toString().isEmpty());

        // Save record and verify cell metadata.
        QVariantMap row1;
        row1.insert(QString::number(fTitle), "Vendor Agreement");
        row1.insert(QString::number(fDoc), blobRef);
        QCOMPARE(backend.saveRecord(0, row1), 1);

        const QVariantMap docCell = backend.records().first().toMap().value("cells").toList().at(1).toMap();
        QCOMPARE(docCell.value("fileName").toString(), QString("contract-2026.pdf"));
        QCOMPARE(docCell.value("fileExt").toString(), QString("PDF"));
        QCOMPARE(docCell.value("fileSizeBytes").toLongLong(), qint64(pdfBytes.size()));

        // Search by filename works, searching internal "blob:" does not.
        backend.setSearchText("contract-2026");
        QCOMPARE(backend.recordCount(), 1);
        backend.setSearchText("blob:");
        QCOMPARE(backend.recordCount(), 0);
        backend.clearFilters();

        // Quick filter by attached filename.
        backend.setFieldFilter(fDoc, "contract-2026.pdf");
        QCOMPARE(backend.recordCount(), 1);
        backend.clearFilters();

        // CSV export writes filename rather than "blob:<id>".
        const QString csvOut = dir.filePath("docs.csv");
        QVERIFY(backend.exportCsvFile(csvOut));
        QFile csvFile(csvOut);
        QVERIFY(csvFile.open(QIODevice::ReadOnly));
        const QString csvText = QString::fromUtf8(csvFile.readAll());
        QVERIFY(csvText.contains("Vendor Agreement,contract-2026.pdf"));
        QVERIFY(!csvText.contains("blob:"));

        // Extract to temp file & save via Save As dialog preserve exact bytes.
        const QString tempPath = backend.extractBlobToTempFile(blobRef);
        QVERIFY(!tempPath.isEmpty());
        QFile tempFile(tempPath);
        QVERIFY(tempFile.open(QIODevice::ReadOnly));
        QCOMPARE(tempFile.readAll(), pdfBytes);

        backend.saveBlobDialog(blobRef);
        QVERIFY(QFile::exists(savedOutPath));
        QFile savedFile(savedOutPath);
        QVERIFY(savedFile.open(QIODevice::ReadOnly));
        QCOMPARE(savedFile.readAll(), pdfBytes);

        // Undo/redo preserves embedded file attachment.
        QVERIFY(backend.deleteRecord(1));
        QCOMPARE(backend.recordCount(), 0);
        backend.undo();
        QCOMPARE(backend.recordCount(), 1);
        QCOMPARE(backend.recordValues(1).value(QString::number(fDoc)).toString(), blobRef);

        // Importing a text file via URL works as well.
        const QString noteRef = backend.importAttachmentUrl(QUrl::fromLocalFile(notePath));
        QVERIFY(noteRef.startsWith("blob:"));
        QCOMPARE(backend.blobInfo(noteRef).value("extension").toString(), QString("TXT"));
    }

    void sampleTablePresets() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("samples.sqlite"));

        QVERIFY(backend.createSampleTable("flowers") > 0);
        QCOMPARE(backend.currentTableName(), QString("Flowers"));
        QCOMPARE(backend.recordCount(), 12);
        QCOMPARE(backend.fields().first().toMap().value("datatype").toString(), QString("Image"));
        QVERIFY(backend.records().first().toMap().value("cells").toList().first().toMap().value("imageUrl").toString().startsWith("image://aikku/"));

        QVERIFY(backend.createSampleTable("vinyl_records") > 0);
        QCOMPARE(backend.currentTableName(), QString("Vinyl Records"));
        QCOMPARE(backend.recordCount(), 12);
        QVERIFY(backend.records().first().toMap().value("cells").toList().first().toMap().value("imageUrl").toString().startsWith("image://aikku/"));

        QVERIFY(backend.createSampleTable("sportswear") > 0);
        QCOMPARE(backend.currentTableName(), QString("Sportswear"));
        QCOMPARE(backend.recordCount(), 12);
        QVERIFY(backend.records().first().toMap().value("cells").toList().first().toMap().value("imageUrl").toString().startsWith("image://aikku/"));

        QVERIFY(backend.createSampleTable("projects") > 0);
        QCOMPARE(backend.currentTableName(), QString("Projects"));
        QCOMPARE(backend.recordCount(), 10);
        QVERIFY(backend.hasFooterRow());

        QVERIFY(backend.createSampleTable("tasks") > 0);
        QCOMPARE(backend.currentTableName(), QString("Tasks"));
        QCOMPARE(backend.recordCount(), 12);

        QVERIFY(backend.createSampleTable("customers") > 0);
        QCOMPARE(backend.currentTableName(), QString("Customers"));
        QCOMPARE(backend.recordCount(), 12);

        QVERIFY(backend.createSampleTable("bank_balance") > 0);
        QCOMPARE(backend.currentTableName(), QString("Bank Balance"));
        QCOMPARE(backend.recordCount(), 15);
        QVERIFY(backend.hasFooterRow());
        // Verify signed income/expense Sum calculates positive net balance accurately.
        const QVariantMap amountField = backend.fields().at(4).toMap();
        QCOMPARE(amountField.value("name").toString(), QString("Amount"));
        QVERIFY(qAbs(amountField.value("footerValue").toDouble() - 7486.20) < 0.01);

        QCOMPARE(backend.tableCount(), 7);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themePortalFallbackLightDarkAndAccent() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QSignalSpy spy(&theme, &Theme::changed);

        // Portal light mode (2) switches to the built-in light palette.
        theme.applyPortalAppearance(2);
        QVERIFY(theme.light());
        QCOMPARE(theme.background(), QColor("#f5f5f7"));
        QCOMPARE(theme.accent(), QColor("#2563eb"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(spy.count(), 1);

        // Portal accent color overrides fallback accent while preserving light mode.
        theme.applyPortalAppearance(2, QColor("#e11d48"));
        QCOMPARE(theme.accent(), QColor("#e11d48"));
        QCOMPARE(theme.colors().value("accent").value<QColor>(), QColor("#e11d48"));
        QCOMPARE(spy.count(), 2);

        // Portal dark mode (1) returns to the dark surface while keeping portal accent.
        theme.applyPortalAppearance(1, QColor("#e11d48"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.background(), QColor("#0e0e10"));
        QCOMPARE(theme.accent(), QColor("#e11d48"));

        // When an Omarchy palette exists, it takes precedence over portal fallback.
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        write(dir.path() + "/theme/colors.toml", "mode = \"dark\"\naccent = \"#123456\"\nbackground = \"#111111\"\n");
        Theme omarchyTheme(dir.path());
        omarchyTheme.applyPortalAppearance(2, QColor("#ffffff"));
        QVERIFY(!omarchyTheme.light());
        QCOMPARE(omarchyTheme.accent(), QColor("#123456"));
        QCOMPARE(omarchyTheme.background(), QColor("#111111"));
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                 "theme_type = \"dark\"\n"
                                                 "accent = \"#112233\"\n"
                                                 "bg = #fafafa # paper\n"
                                                 "foreground = '#202020'\n"
                                                 "color1 = \"#aa0000\"\n");

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        write(hypr.filePath("response.json"), "{\"int\":4}");
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        write(hypr.filePath("response.json"), "{\"int\":10}");
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        write(hypr.filePath("response.json"), "{\"int\":4}");
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        write(hypr.filePath("response.json"), "{\"int\":8}");
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorResolvesSystemLocaleFallback() {
        QTemporaryDir dir;
        write(dir.path() + "/fr.json", R"({"Save": "Enregistrer"})");
        write(dir.path() + "/da.json", R"({"Save": "Gem"})");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        QCOMPARE(Translator::resolveSystemLanguage(QLocale("fr_FR"), dir.path()), QString("fr"));
        QCOMPARE(Translator::resolveSystemLanguage(QLocale("da_DK"), dir.path()), QString("da"));
        QCOMPARE(Translator::resolveSystemLanguage(QLocale("pt_BR"), dir.path()), QString("pt-BR"));
        QCOMPARE(Translator::resolveSystemLanguage(QLocale("pt_PT"), dir.path()), QString("pt"));
        QCOMPARE(Translator::resolveSystemLanguage(QLocale("ja_JP"), dir.path()), QString("en"));
        QCOMPARE(Translator::resolveSystemLanguage(QLocale::c(), dir.path()), QString("en"));
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        write(dir.path() + "/da.json", R"({"Save": "Gem"})");
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        write(dir.path() + "/omarchy/language", "da\n");
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        write(dir.path() + "/language", "ru\n");
        write(dir.path() + "/en.json", R"({"%n records": {"one": "%n record", "other": "%n records"},
                                           "%n files": {"one": "%n file", "other": "%n files"}})");
        write(dir.path() + "/ru.json", R"({"%n records": {"one": "%n запись", "few": "%n записи", "many": "%n записей", "other": "%n записи"}})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n records", nullptr, 21), QString("%n запись"));
        QCOMPARE(translator.translate("Main", "%n records", nullptr, 22), QString("%n записи"));
        QCOMPARE(translator.translate("Main", "%n records", nullptr, 25), QString("%n записей"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
        QCOMPARE(Translator::pluralCategory("ar", 11), QString("many"));
        QCOMPARE(Translator::pluralCategory("ja", 1), QString("other"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            if (!QFile::exists(":/i18n/" + code + ".json"))
                problems << code + ": missing from resources.qrc (:/i18n/" + code + ".json)";
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void qmlWindowLoadsAndRendersSampleTable() {
        QTemporaryDir dir;
        QQuickStyle::setStyle("Material");
        Translator translator(dir.filePath("language"), ":/i18n");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(dir.filePath("ui.sqlite"));
        backend.createSampleTable();

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.addImageProvider("aikku", new BlobImageProvider(&backend));
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        QTest::qWait(80);
        const QImage grab = window->grabWindow();
        QVERIFY(!grab.isNull());
        QCOMPARE(grab.width(), 1120);
        QCOMPARE(grab.height(), 720);

        // Drive keyboard shortcuts directly on the active window.
        QTest::keyClick(window, '?');
        QTRY_COMPARE(window->property("helpVisible").toBool(), true);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_COMPARE(window->property("helpVisible").toBool(), false);
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(backend.selectedRowIndex(), 1);
        QTest::keyClick(window, Qt::Key_Up);
        QCOMPARE(backend.selectedRowIndex(), 0);

        // Verify the sample table's built-in product photos are embedded and rendered in column 0.
        QCOMPARE(backend.fieldCount(), 8);
        QCOMPARE(backend.recordCount(), 25);
        QCOMPARE(backend.fields().first().toMap().value("datatype").toString(), QString("Image"));
        auto *sampleThumb = findVisualItem(window->contentItem(), "gridImageThumb_0_0");
        QVERIFY(sampleThumb != nullptr);
        QVERIFY(sampleThumb->isVisible());

        // Open Add Record dialog via Space / openRecordDialog(0) and verify form fields are visible and interactive.
        QMetaObject::invokeMethod(window, "openRecordDialog", Q_ARG(QVariant, 0));
        QTest::qWait(80);
        QCOMPARE(window->property("recordDialogVisible").toBool(), true);

        auto *panel = findVisualItem(window->contentItem(), "recordDialogPanel");
        auto *fieldsCol = findVisualItem(window->contentItem(), "recordFieldsCol");
        QVERIFY(panel != nullptr && fieldsCol != nullptr);
        QVERIFY(panel->height() > 300);
        QVERIFY(fieldsCol->height() > 200);

        auto *input1 = findVisualItem(fieldsCol, "recordFieldInput_1");
        auto *input4 = findVisualItem(fieldsCol, "recordFieldInput_4");
        auto *input5 = findVisualItem(fieldsCol, "recordFieldInput_5");
        QVERIFY(input1 != nullptr && input4 != nullptr && input5 != nullptr);
        QVERIFY(input1->width() > 200);
        QVERIFY(input1->isVisible());

        // Enter values into the form inputs and submit.
        input1->setProperty("text", "Framework Laptop 13");
        input4->setProperty("text", "3");
        input5->setProperty("text", "1100");
        QTest::qWait(40);

        QMetaObject::invokeMethod(window, "submitRecordDialog", Q_ARG(QVariant, false));
        QTest::qWait(50);
        QCOMPARE(window->property("recordDialogVisible").toBool(), false);
        QCOMPARE(backend.recordCount(), 26);

        // Verify that columns automatically expand to fit long field values and enable horizontal scrolling.
        const int fEmail = backend.addField("Email", "Email", "", false, false);
        const int fUrl = backend.addField("Website", "URL", "", false, false);
        QVERIFY(fEmail > 0 && fUrl > 0);

        QVariantMap longRow = backend.recordValues(1);
        longRow.insert(QString::number(fEmail), "christopher.alexander.longname@enterprise-domain.example.org");
        longRow.insert(QString::number(fUrl), "https://inventory.enterprise-domain.example.org/assets/hardware/thinkpad-x1");
        QVERIFY(backend.saveRecord(1, longRow) > 0);
        QTest::qWait(50);

        auto *horizFlick = findVisualItem(window->contentItem(), "horizFlick");
        QVERIFY(horizFlick != nullptr);
        const double contentW = horizFlick->property("contentWidth").toDouble();
        const double viewportW = horizFlick->width();
        QVERIFY2(contentW > viewportW, qPrintable(QString("Expected contentWidth (%1) > viewportWidth (%2)").arg(contentW).arg(viewportW)));

        const int emailColW = backend.fieldDetails(fEmail).value("contentWidth").toInt();
        QVERIFY2(emailColW >= 300, qPrintable(QString("Expected email column width >= 300, got %1").arg(emailColW)));

        // Open Manage Table Attributes dialog and select "Relation" datatype.
        QMetaObject::invokeMethod(window, "openFieldsDialog");
        QTest::qWait(50);
        QCOMPARE(window->property("fieldsDialogVisible").toBool(), true);

        auto *fieldsDialogPanel = findVisualItem(window->contentItem(), "fieldsDialogPanel");
        auto *fieldFormBox = findVisualItem(window->contentItem(), "fieldFormBox");
        auto *requiredCheck = findVisualItem(window->contentItem(), "fieldFormRequiredCheck");
        QVERIFY(fieldsDialogPanel != nullptr && fieldFormBox != nullptr && requiredCheck != nullptr);

        window->setProperty("fieldFormDatatype", "Relation");
        QMetaObject::invokeMethod(window, "setRelationTarget", Q_ARG(QVariant, backend.currentTableName()), Q_ARG(QVariant, ""));
        QTest::qWait(50);

        const QPointF reqTopLeftInBox = requiredCheck->mapToItem(fieldFormBox, QPointF(0, 0));
        const QPointF reqBottomRightInBox = requiredCheck->mapToItem(fieldFormBox, QPointF(requiredCheck->width(), requiredCheck->height()));
        QVERIFY2(reqTopLeftInBox.x() >= 0 && reqTopLeftInBox.y() >= 0
                 && reqBottomRightInBox.x() <= fieldFormBox->width()
                 && reqBottomRightInBox.y() <= fieldFormBox->height(),
                 qPrintable(QString("Expected Required checkbox inside attribute form box (%1x%2), got bottom-right (%3,%4)")
                            .arg(fieldFormBox->width()).arg(fieldFormBox->height())
                            .arg(reqBottomRightInBox.x()).arg(reqBottomRightInBox.y())));

        const QPointF boxBottomRightInPanel = fieldFormBox->mapToItem(fieldsDialogPanel, QPointF(fieldFormBox->width(), fieldFormBox->height()));
        QVERIFY2(boxBottomRightInPanel.y() <= fieldsDialogPanel->height(),
                 qPrintable(QString("Expected attribute form box bottom (%1) <= dialog panel height (%2)")
                            .arg(boxBottomRightInPanel.y()).arg(fieldsDialogPanel->height())));

        // Close attributes dialog, add an Image attribute, attach an image, and verify grid thumbnail + click-to-zoom lightbox.
        window->setProperty("fieldsDialogVisible", false);
        const int fPhoto = backend.addField("Photo", "Image", "", false, false);
        QVERIFY(fPhoto > 0);

        const QString imgFile = dir.filePath("laptop.png");
        QImage sampleImg(320, 200, QImage::Format_ARGB32);
        sampleImg.fill(QColor(80, 180, 120));
        QVERIFY(sampleImg.save(imgFile, "PNG"));

        const QString blobRef = backend.importImageFile(imgFile);
        QVERIFY(blobRef.startsWith("blob:"));

        const int topRecIdx = backend.records().first().toMap().value("recordIndex").toInt();
        QVariantMap rowWithImg = backend.recordValues(topRecIdx);
        rowWithImg.insert(QString::number(fPhoto), blobRef);
        QVERIFY(backend.saveRecord(topRecIdx, rowWithImg) > 0);
        QTest::qWait(80);

        // Verify the image thumbnail is visible in the records grid.
        const int photoColIdx = backend.fieldCount() - 1;
        auto *gridThumb = findVisualItem(window->contentItem(), QString("gridImageThumb_0_%1").arg(photoColIdx));
        QVERIFY(gridThumb != nullptr);
        QVERIFY(gridThumb->isVisible());
        QCOMPARE(gridThumb->width(), 40.0);
        QCOMPARE(gridThumb->height(), 40.0);

        // Verify the record form renders the Image field picker box properly.
        QMetaObject::invokeMethod(window, "openRecordDialog", Q_ARG(QVariant, topRecIdx));
        QTest::qWait(60);
        auto *recordImgField = findVisualItem(window->contentItem(), QString("recordImageField_%1").arg(photoColIdx));
        QVERIFY(recordImgField != nullptr);
        QVERIFY(recordImgField->isVisible());
        QCOMPARE(recordImgField->height(), 84.0);
        QMetaObject::invokeMethod(window, "closeRecordDialog");
        QTest::qWait(40);

        // Verify the click-to-zoom lightbox opens, loads the embedded image, zooms, and closes cleanly.
        const QString imgUrl = backend.imageUrl(blobRef);
        QMetaObject::invokeMethod(window, "openImagePreview",
                                  Q_ARG(QVariant, imgUrl),
                                  Q_ARG(QVariant, QString("laptop.png")),
                                  Q_ARG(QVariant, 320),
                                  Q_ARG(QVariant, 200),
                                  Q_ARG(QVariant, QString("Photo")));
        QTest::qWait(80);
        QCOMPARE(window->property("imagePreviewVisible").toBool(), true);

        auto *previewOverlay = findVisualItem(window->contentItem(), "imagePreviewOverlay");
        auto *previewPanel = findVisualItem(window->contentItem(), "imagePreviewPanel");
        auto *previewImg = findVisualItem(window->contentItem(), "imagePreviewImage");
        auto *previewCloseBtn = findVisualItem(window->contentItem(), "imagePreviewCloseBtn");
        QVERIFY(previewOverlay != nullptr && previewPanel != nullptr && previewImg != nullptr && previewCloseBtn != nullptr);
        QVERIFY(previewOverlay->isVisible());
        QVERIFY(previewPanel->width() <= 760.0 && previewPanel->height() <= 540.0);
        QCOMPARE(previewImg->property("implicitWidth").toInt(), 320);
        QCOMPARE(previewImg->property("implicitHeight").toInt(), 200);

        QMetaObject::invokeMethod(window, "adjustImagePreviewZoom", Q_ARG(QVariant, 1.0));
        QCOMPARE(window->property("imagePreviewZoom").toDouble(), 2.0);

        // Clicking the Close button closes the preview without leaking clicks to Delete buttons underneath.
        const QPoint closeCenter = previewCloseBtn->mapToScene(
            QPointF(previewCloseBtn->width() / 2.0, previewCloseBtn->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, closeCenter);
        QTest::qWait(60);
        QCOMPARE(window->property("imagePreviewVisible").toBool(), false);
        QCOMPARE(window->property("deleteTableConfirmVisible").toBool(), false);
        QCOMPARE(window->property("deleteRecordConfirmVisible").toBool(), false);

        // Add a File attribute, attach a PDF, and verify grid chip + record form attachment box.
        const int fManual = backend.addField("Manual", "File", "", false, false);
        QVERIFY(fManual > 0);
        const QString pdfFile = dir.filePath("manual.pdf");
        write(pdfFile, "%PDF-1.4\n%%EOF\n");
        const QString pdfRef = backend.importAttachmentFile(pdfFile);
        QVERIFY(pdfRef.startsWith("blob:"));

        QVariantMap rowWithFile = backend.recordValues(topRecIdx);
        rowWithFile.insert(QString::number(fManual), pdfRef);
        QVERIFY(backend.saveRecord(topRecIdx, rowWithFile) > 0);
        QTest::qWait(80);

        const int fileColIdx = backend.fieldCount() - 1;
        auto *gridFileChip = findVisualItem(window->contentItem(), QString("gridFileChip_0_%1").arg(fileColIdx));
        QVERIFY(gridFileChip != nullptr);
        QVERIFY(gridFileChip->isVisible());

        QMetaObject::invokeMethod(window, "openRecordDialog", Q_ARG(QVariant, topRecIdx));
        QTest::qWait(60);
        auto *recordFileField = findVisualItem(window->contentItem(), QString("recordFileField_%1").arg(fileColIdx));
        QVERIFY(recordFileField != nullptr);
        QVERIFY(recordFileField->isVisible());
        QCOMPARE(recordFileField->height(), 84.0);
        QMetaObject::invokeMethod(window, "closeRecordDialog");

        // Verify Sample Table Chooser modal opens and clicking a preset card creates it with the busy overlay.
        const int tablesBefore = backend.tableCount();
        auto *busyOverlay = findVisualItem(window->contentItem(), "busyOverlay");
        QVERIFY(busyOverlay != nullptr);
        QCOMPARE(busyOverlay->isVisible(), false);

        window->setProperty("sampleDialogVisible", true);
        QTest::qWait(50);
        auto *samplePanel = findVisualItem(window->contentItem(), "sampleDialogPanel");
        auto *sampleCloseBtn = findVisualItem(window->contentItem(), "sampleDialogCloseBtn");
        auto *flowersCard = findVisualItem(window->contentItem(), "samplePresetCard_flowers");
        auto *vinylCard = findVisualItem(window->contentItem(), "samplePresetCard_vinyl_records");
        auto *carsCard = findVisualItem(window->contentItem(), "samplePresetCard_cars");
        QVERIFY(samplePanel != nullptr && sampleCloseBtn != nullptr && flowersCard != nullptr && vinylCard != nullptr);
        QVERIFY(carsCard == nullptr);
        QVERIFY(flowersCard->isVisible());
        QVERIFY(vinylCard->isVisible());
        const QPointF closeTopRight = sampleCloseBtn->mapToItem(samplePanel, QPointF(sampleCloseBtn->width(), 0));
        QVERIFY2(closeTopRight.x() <= samplePanel->width() - 16 && closeTopRight.x() >= samplePanel->width() - 24
                 && closeTopRight.y() >= 16 && closeTopRight.y() <= 24,
                 qPrintable(QString("Expected Close button aligned to top-right inside sample panel (%1x%2), got top-right (%3,%4)")
                            .arg(samplePanel->width()).arg(samplePanel->height())
                            .arg(closeTopRight.x()).arg(closeTopRight.y())));

        const QPoint cardCenter = flowersCard->mapToScene(
            QPointF(flowersCard->width() / 2.0, flowersCard->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, cardCenter);
        QCOMPARE(window->property("sampleDialogVisible").toBool(), false);
        QCOMPARE(backend.busy(), true);
        QCOMPARE(busyOverlay->isVisible(), true);
        QTRY_COMPARE(backend.busy(), false);
        QCOMPARE(busyOverlay->isVisible(), false);
        QCOMPARE(backend.tableCount(), tablesBefore + 1);
        QCOMPARE(backend.currentTableName(), QString("Flowers"));
        QCOMPARE(backend.recordCount(), 12);

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void dbCryptoRoundTripAndTamperDetection() {
        DbCrypto::KeyMaterial mat;
        QString err;
        QVERIFY2(DbCrypto::createKeyMaterial("Hunter2!", &mat, &err), qPrintable(err));
        QVERIFY(mat.valid);
        QVERIFY(DbCrypto::verifyPassword("Hunter2!", mat));
        QVERIFY(!DbCrypto::verifyPassword("WrongPass", mat));

        const QByteArray payload("SQLite format 3\0sensitive-payload-12345", 39);
        QByteArray ct1, ct2;
        QVERIFY2(DbCrypto::encryptBytes(payload, mat, &ct1, &err), qPrintable(err));
        QVERIFY2(DbCrypto::encryptBytes(payload, mat, &ct2, &err), qPrintable(err));
        QVERIFY(DbCrypto::isEncryptedHeader(ct1));
        QVERIFY(ct1 != ct2); // Fresh random nonce each save.
        QVERIFY(!ct1.contains("sensitive-payload"));

        QByteArray decrypted;
        DbCrypto::KeyMaterial unlockedMat;
        bool wrongPass = false;
        QVERIFY2(DbCrypto::decryptBytes(ct1, "Hunter2!", &decrypted, &unlockedMat, &wrongPass, &err), qPrintable(err));
        QCOMPARE(decrypted, payload);
        QVERIFY(!wrongPass);
        QVERIFY(unlockedMat.valid);

        // Wrong password fails authentication.
        QByteArray badOut;
        QVERIFY(!DbCrypto::decryptBytes(ct1, "NotHunter2!", &badOut, nullptr, &wrongPass, &err));
        QVERIFY(wrongPass);

        // Tampering with ciphertext or authenticated header fails decryption.
        QByteArray tamperedCt = ct1;
        tamperedCt[tamperedCt.size() - 1] = tamperedCt[tamperedCt.size() - 1] ^ 0x01;
        QVERIFY(!DbCrypto::decryptBytes(tamperedCt, "Hunter2!", &badOut, nullptr, &wrongPass, &err));

        QByteArray tamperedHdr = ct1;
        tamperedHdr[10] = tamperedHdr[10] ^ 0x01;
        QVERIFY(!DbCrypto::decryptBytes(tamperedHdr, "Hunter2!", &badOut, nullptr, &wrongPass, &err));
    }

    void passwordEncryptionLockChangeRemoveAndAutoLock() {
        QTemporaryDir dir;
        const QString dbPath = dir.filePath("vault.sqlite");

        // Create an unencrypted database with records and an embedded image.
        const QString imgPath = dir.filePath("secret.png");
        QImage img(64, 64, QImage::Format_ARGB32);
        img.fill(QColor(15, 160, 90));
        QVERIFY(img.save(imgPath, "PNG"));

        int fSecret = 0;
        int fPhoto = 0;
        QString blobRef;
        {
            Backend backend(dbPath);
            QVERIFY(!backend.isEncrypted());
            QVERIFY(!backend.isLocked());

            QVERIFY(backend.createTable("Vault", true) > 0);
            fSecret = backend.addField("Secret", "Text", "", true, false);
            fPhoto = backend.addField("Photo", "Image", "", false, false);
            QVERIFY(fSecret > 0 && fPhoto > 0);

            blobRef = backend.importImageFile(imgPath);
            QVERIFY(blobRef.startsWith("blob:"));

            QVariantMap r1;
            r1.insert(QString::number(fSecret), "TopSecret-Alpha-99");
            r1.insert(QString::number(fPhoto), blobRef);
            QCOMPARE(backend.saveRecord(0, r1), 1);

            // Empty password is rejected.
            QVERIFY(!backend.setPassword(""));
            QVERIFY(!backend.isEncrypted());

            // Encrypt database on disk.
            QVERIFY2(backend.setPassword("MasterPass#1"), qPrintable(backend.errorMessage()));
            QVERIFY(backend.isEncrypted());
            QVERIFY(!backend.isLocked());
            QVERIFY(DbCrypto::isEncryptedFile(dbPath));

            // Plaintext must not appear in the encrypted file on disk.
            QFile onDisk(dbPath);
            QVERIFY(onDisk.open(QIODevice::ReadOnly));
            const QByteArray diskBytes = onDisk.readAll();
            onDisk.close();
            QVERIFY(!diskBytes.startsWith("SQLite format 3"));
            QVERIFY(!diskBytes.contains("TopSecret-Alpha-99"));

            // Mutations while unlocked persist encrypted to disk.
            QVariantMap r2;
            r2.insert(QString::number(fSecret), "TopSecret-Beta-77");
            QCOMPARE(backend.saveRecord(0, r2), 2);
            QCOMPARE(backend.recordCount(), 2);

            // Embedded image remains readable via threadSafeDatabasePath while unlocked.
            const QImage loadedWhileUnlocked = Backend::loadBlobImageFromFile(
                backend.threadSafeDatabasePath(), Backend::parseBlobId(blobRef));
            QCOMPARE(loadedWhileUnlocked.size(), QSize(64, 64));

            // Lock clears in-memory data and wipes working path.
            backend.lock();
            QVERIFY(backend.isLocked());
            QCOMPARE(backend.tableCount(), 0);
            QCOMPARE(backend.recordCount(), 0);
            QVERIFY(backend.threadSafeDatabasePath().isEmpty());

            // Wrong password fails unlock.
            QVERIFY(!backend.unlock("WrongPass"));
            QVERIFY(backend.isLocked());
            QVERIFY(!backend.errorMessage().isEmpty());

            // Right password unlocks and restores everything.
            QVERIFY2(backend.unlock("MasterPass#1"), qPrintable(backend.errorMessage()));
            QVERIFY(!backend.isLocked());
            QCOMPARE(backend.tableCount(), 1);
            QCOMPARE(backend.recordCount(), 2);
        }

        // Re-opening the encrypted file with a fresh Backend starts locked.
        {
            Backend reopened(dbPath);
            QVERIFY(reopened.isEncrypted());
            QVERIFY(reopened.isLocked());
            QCOMPARE(reopened.tableCount(), 0);

            QVERIFY2(reopened.unlock("MasterPass#1"), qPrintable(reopened.errorMessage()));
            QCOMPARE(reopened.tableCount(), 1);
            QCOMPARE(reopened.recordCount(), 2);
            const QImage loadedImg = Backend::loadBlobImageFromFile(
                reopened.threadSafeDatabasePath(), Backend::parseBlobId(blobRef));
            QCOMPARE(loadedImg.size(), QSize(64, 64));

            // Change password rejects wrong current password, accepts right one.
            QVERIFY(!reopened.changePassword("BadCurrent", "NewPass#2"));
            QVERIFY2(reopened.changePassword("MasterPass#1", "NewPass#2"), qPrintable(reopened.errorMessage()));
            reopened.lock();
            QVERIFY(!reopened.unlock("MasterPass#1"));
            QVERIFY2(reopened.unlock("NewPass#2"), qPrintable(reopened.errorMessage()));

            // Auto-lock fires automatically after inactivity timeout.
            reopened.setAutoLockTimeoutMsForTest(80);
            QTRY_COMPARE_WITH_TIMEOUT(reopened.isLocked(), true, 1500);
            QVERIFY(!reopened.lockNotice().isEmpty());

            // Unlock again and remove password protection.
            QVERIFY2(reopened.unlock("NewPass#2"), qPrintable(reopened.errorMessage()));
            QVERIFY(reopened.lockNotice().isEmpty());
            QVERIFY(!reopened.removePassword("WrongCurrent"));
            QVERIFY2(reopened.removePassword("NewPass#2"), qPrintable(reopened.errorMessage()));
            QVERIFY(!reopened.isEncrypted());
            QVERIFY(!reopened.isLocked());
            QVERIFY(!DbCrypto::isEncryptedFile(dbPath));
        }

        // Re-opening after removing password opens directly unlocked with all data intact.
        {
            Backend plainReopened(dbPath);
            QVERIFY(!plainReopened.isEncrypted());
            QVERIFY(!plainReopened.isLocked());
            QCOMPARE(plainReopened.tableCount(), 1);
            QCOMPARE(plainReopened.recordCount(), 2);
        }
    }

    void passwordProtectionWindowUi() {
        QTemporaryDir dir;
        Translator translator(dir.filePath("language"));
        QCoreApplication::installTranslator(&translator);

        Theme theme(dir.path(), nullptr, dir.filePath("no-hyprctl"), {});
        Backend backend(dir.filePath("ui-vault.sqlite"));
        QVERIFY(backend.createTable("Notes", true) > 0);
        const int fTitle = backend.addField("Title", "Text", "", true, false);
        QVariantMap row;
        row.insert(QString::number(fTitle), "Private memo");
        QCOMPARE(backend.saveRecord(0, row), 1);

        QQmlApplicationEngine engine;
        engine.addImageProvider("aikku", new BlobImageProvider(&backend));
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        QStringList warnings;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, &engine, [&](const QList<QQmlError> &list) {
            for (const QQmlError &e : list)
                warnings << e.toString();
        });
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *protectBtn = findVisualItem(window->contentItem(), "protectDbBtn");
        auto *lockBtn = findVisualItem(window->contentItem(), "lockNowBtn");
        auto *unlockOverlay = findVisualItem(window->contentItem(), "unlockOverlay");
        QVERIFY(protectBtn != nullptr && lockBtn != nullptr && unlockOverlay != nullptr);
        QVERIFY(protectBtn->isVisible());
        QVERIFY(!lockBtn->isVisible());
        QVERIFY(!unlockOverlay->isVisible());

        // Open password dialog, encrypt the database via UI inputs.
        QMetaObject::invokeMethod(window, "openPasswordDialog");
        QTest::qWait(50);
        QCOMPARE(window->property("passwordDialogVisible").toBool(), true);

        auto *newPwd = findVisualItem(window->contentItem(), "newPasswordInput");
        auto *confirmPwd = findVisualItem(window->contentItem(), "confirmPasswordInput");
        auto *submitBtn = findVisualItem(window->contentItem(), "passwordDialogSubmitBtn");
        QVERIFY(newPwd != nullptr && confirmPwd != nullptr && submitBtn != nullptr);

        // Mismatched confirmation shows validation error and keeps dialog open.
        newPwd->setProperty("text", "UiSecret!9");
        confirmPwd->setProperty("text", "Mismatch");
        QMetaObject::invokeMethod(window, "submitPasswordDialog");
        QCOMPARE(window->property("passwordDialogVisible").toBool(), true);
        QVERIFY(!window->property("passwordDialogError").toString().isEmpty());
        QVERIFY(!backend.isEncrypted());

        // Matching confirmation encrypts database and closes dialog.
        confirmPwd->setProperty("text", "UiSecret!9");
        QMetaObject::invokeMethod(window, "submitPasswordDialog");
        QTest::qWait(50);
        QCOMPARE(window->property("passwordDialogVisible").toBool(), false);
        QVERIFY(backend.isEncrypted());
        QVERIFY(!backend.isLocked());
        QVERIFY(lockBtn->isVisible());

        // Click Lock button -> full-screen unlock overlay appears.
        const QPoint lockCenter = lockBtn->mapToScene(QPointF(lockBtn->width() / 2.0, lockBtn->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, lockCenter);
        QTest::qWait(50);
        QVERIFY(backend.isLocked());
        QVERIFY(unlockOverlay->isVisible());

        // Wrong password stays locked; right password unlocks.
        auto *unlockInput = findVisualItem(window->contentItem(), "unlockPasswordInput");
        QVERIFY(unlockInput != nullptr);
        unlockInput->setProperty("text", "WrongSecret");
        QMetaObject::invokeMethod(window, "submitUnlock");
        QVERIFY(backend.isLocked());
        QVERIFY(!backend.errorMessage().isEmpty());

        unlockInput->setProperty("text", "UiSecret!9");
        QMetaObject::invokeMethod(window, "submitUnlock");
        QTest::qWait(50);
        QVERIFY(!backend.isLocked());
        QVERIFY(!unlockOverlay->isVisible());
        QCOMPARE(backend.recordCount(), 1);

        // Open password dialog and remove password protection.
        QMetaObject::invokeMethod(window, "openPasswordDialog");
        QTest::qWait(40);
        window->setProperty("passwordDialogTab", 1);
        auto *curPwd = findVisualItem(window->contentItem(), "currentPasswordInput");
        QVERIFY(curPwd != nullptr);
        curPwd->setProperty("text", "UiSecret!9");
        QMetaObject::invokeMethod(window, "submitPasswordDialog");
        QTest::qWait(40);
        QCOMPARE(window->property("passwordDialogVisible").toBool(), false);
        QVERIFY(!backend.isEncrypted());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void multiSelectAndPrintRenderer() {
        QTemporaryDir dir;
        FakeFilePicker picker;
        FakePrintService printer;
        Backend backend(dir.filePath("print.sqlite"), &picker, &printer);

        QVERIFY(backend.createSampleTable("inventory") > 0);
        QCOMPARE(backend.recordCount(), 25);
        QCOMPARE(backend.checkedRecordCount(), 0);
        QCOMPARE(backend.allVisibleChecked(), false);

        // Select 3 specific records by recordIndex.
        const int r0 = backend.records().at(0).toMap().value("recordIndex").toInt();
        const int r1 = backend.records().at(1).toMap().value("recordIndex").toInt();
        const int r2 = backend.records().at(2).toMap().value("recordIndex").toInt();

        backend.toggleRecordChecked(r0);
        backend.toggleRecordChecked(r1);
        backend.toggleRecordChecked(r2);
        QCOMPARE(backend.checkedRecordCount(), 3);
        QVERIFY(backend.isRecordChecked(r0));
        QVERIFY(backend.isRecordChecked(r1));
        QVERIFY(backend.isRecordChecked(r2));

        // Build selected print job: contains only the 3 selected records and recomputes footer totals strictly over them.
        const RecordPrinter::PrintJob selJob = backend.buildPrintJob("selected", true);
        QCOMPARE(selJob.records.size(), 3);
        QVERIFY(selJob.hasFooterRow);
        QVERIFY(!selJob.blobImages.isEmpty());

        const RecordPrinter::PrintJob allJob = backend.buildPrintJob("filtered", true);
        QCOMPARE(allJob.records.size(), 25);
        // Verify selected sum is strictly smaller than full table sum for the Total column.
        double selTotal = 0.0, allTotal = 0.0;
        for (const auto &f : selJob.fields)
            if (f.hasFooter && f.operation == "Sum") selTotal += f.footerValue;
        for (const auto &f : allJob.fields)
            if (f.hasFooter && f.operation == "Sum") allTotal += f.footerValue;
        QVERIFY(selTotal > 0.0 && selTotal < allTotal);

        // Paginate both Table and Cards layouts and verify multi-page pagination for 25 records.
        const auto tableOpts = Backend::makePrintOptions("table", "auto", "a4", true, true, true, QColor("#2563eb"));
        const auto tableLayout = RecordPrinter::paginate(allJob, tableOpts);
        QVERIFY(tableLayout.effectiveLandscape); // Inventory has 8 columns -> Auto picks Landscape.
        QVERIFY(tableLayout.pageCount() >= 2);

        const auto cardsOpts = Backend::makePrintOptions("cards", "portrait", "a4", true, true, true, QColor("#2563eb"));
        const auto cardsLayout = RecordPrinter::paginate(selJob, cardsOpts);
        QVERIFY(!cardsLayout.effectiveLandscape);
        QCOMPARE(cardsLayout.pageCount(), 1);
        QCOMPARE(cardsLayout.pages.first().cards.size(), 3);
        QVERIFY(cardsLayout.pages.first().showSummaryCard);

        // Export selected records to PDF via FilePicker dialog flow and verify PDF header.
        const QString pdfPath = dir.filePath("inventory-selected.pdf");
        picker.nextPdfSaveUrl = QUrl::fromLocalFile(pdfPath);
        backend.savePrintPdfDialog("selected", "table", "auto", "a4", true, true, true, QColor("#2563eb"));
        QVERIFY(QFile::exists(pdfPath));
        QFile pdfFile(pdfPath);
        QVERIFY(pdfFile.open(QIODevice::ReadOnly));
        const QByteArray pdfBytes = pdfFile.readAll();
        QVERIFY(pdfBytes.startsWith("%PDF-"));
        QVERIFY(pdfBytes.size() > 2048);

        // Export Cards layout PDF directly.
        const QString cardsPdfPath = dir.filePath("inventory-cards.pdf");
        QVERIFY(backend.exportPrintPdf(cardsPdfPath, "selected", "cards", "portrait", "letter", true, true, true, QColor("#FFD60A")));
        QVERIFY(QFile::exists(cardsPdfPath));

        // Send to PrintService and verify job details & notice.
        backend.printRecordsDialog("selected", "table", "landscape", "a4", true, true, true, QColor("#2563eb"));
        QCOMPARE(printer.callCount, 1);
        QCOMPARE(printer.lastTitle, QString("Inventory"));
        QCOMPARE(printer.lastJob.records.size(), 3);
        QVERIFY(backend.noticeMessage().contains("Inventory"));

        // Select all & clear all visible records.
        backend.toggleAllVisibleChecked();
        QCOMPARE(backend.checkedRecordCount(), 25);
        QCOMPARE(backend.allVisibleChecked(), true);
        backend.toggleAllVisibleChecked();
        QCOMPARE(backend.checkedRecordCount(), 0);
        QCOMPARE(backend.allVisibleChecked(), false);

        // Deleting a checked record prunes it from selection.
        backend.setRecordChecked(r0, true);
        QCOMPARE(backend.checkedRecordCount(), 1);
        QVERIFY(backend.deleteRecord(r0));
        QCOMPARE(backend.checkedRecordCount(), 0);
    }

    void printDialogWindowUi() {
        QTemporaryDir dir;
        Translator translator(dir.filePath("language"), ":/i18n");
        QCoreApplication::installTranslator(&translator);

        FakeFilePicker picker;
        FakePrintService printer;
        Theme theme(dir.path(), nullptr, dir.filePath("no-hyprctl"), {});
        Backend backend(dir.filePath("print-ui.sqlite"), &picker, &printer);
        QVERIFY(backend.createSampleTable("inventory") > 0);

        QQmlApplicationEngine engine;
        engine.addImageProvider("aikku", new BlobImageProvider(&backend));
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        QStringList warnings;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, &engine, [&](const QList<QQmlError> &list) {
            for (const QQmlError &e : list)
                warnings << e.toString();
        });
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        // Click two row selection checkboxes in the grid.
        auto *chk0 = findVisualItem(window->contentItem(), "rowSelectCheck_0");
        auto *chk1 = findVisualItem(window->contentItem(), "rowSelectCheck_1");
        QVERIFY(chk0 != nullptr && chk1 != nullptr);

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          chk0->mapToScene(QPointF(chk0->width() / 2.0, chk0->height() / 2.0)).toPoint());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          chk1->mapToScene(QPointF(chk1->width() / 2.0, chk1->height() / 2.0)).toPoint());
        QTest::qWait(40);
        QCOMPARE(backend.checkedRecordCount(), 2);

        // Open Print dialog -> defaults to "selected" scope with 2 records.
        auto *printBtn = findVisualItem(window->contentItem(), "printTableBtn");
        QVERIFY(printBtn != nullptr && printBtn->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          printBtn->mapToScene(QPointF(printBtn->width() / 2.0, printBtn->height() / 2.0)).toPoint());
        QTest::qWait(80);
        QCOMPARE(window->property("printDialogVisible").toBool(), true);
        QCOMPARE(window->property("printScope").toString(), QString("selected"));

        auto *preview = findVisualItem(window->contentItem(), "printPreviewItem");
        QVERIFY(preview != nullptr && preview->isVisible());
        QCOMPARE(preview->property("recordCount").toInt(), 2);
        QVERIFY(preview->property("pageCount").toInt() >= 1);

        // Switch to Cards layout and verify preview updates.
        auto *cardsBtn = findVisualItem(window->contentItem(), "printLayout_cards");
        QVERIFY(cardsBtn != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          cardsBtn->mapToScene(QPointF(cardsBtn->width() / 2.0, cardsBtn->height() / 2.0)).toPoint());
        QTest::qWait(60);
        QCOMPARE(window->property("printLayoutMode").toString(), QString("cards"));
        QCOMPARE(preview->property("recordCount").toInt(), 2);

        // Grab rendered window image to confirm PrintPreviewItem paints cleanly.
        const QImage grab = window->grabWindow();
        QVERIFY(!grab.isNull());

        // Trigger Print button -> invokes FakePrintService and closes dialog.
        auto *submitBtn = findVisualItem(window->contentItem(), "printSubmitBtn");
        QVERIFY(submitBtn != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          submitBtn->mapToScene(QPointF(submitBtn->width() / 2.0, submitBtn->height() / 2.0)).toPoint());
        QTest::qWait(60);
        QCOMPARE(window->property("printDialogVisible").toBool(), false);
        QCOMPARE(printer.callCount, 1);
        QCOMPARE(printer.lastJob.records.size(), 2);
        QCOMPARE(printer.lastOptions.layoutMode, RecordPrinter::LayoutMode::Cards);

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void sqlAssistantValidationExtractionAndExecution() {
        // SQL extraction from markdown fences, reasoning blocks, and prose.
        QCOMPARE(SqlAssistant::extractSqlFromResponse(
                     "<think>Let me think...</think>\n```sql\nSELECT record_index, \"Item\" FROM \"Inventory\";\n```"),
                 QStringLiteral("SELECT record_index, \"Item\" FROM \"Inventory\""));
        QCOMPARE(SqlAssistant::extractSqlFromResponse(
                     "Here is your query:\nSELECT COUNT(*) FROM \"Inventory\";"),
                 QStringLiteral("SELECT COUNT(*) FROM \"Inventory\""));

        // Read-only SQL validation.
        QString err;
        QVERIFY(SqlAssistant::validateReadOnlySql("SELECT record_index, \"Item\" FROM \"Inventory\" WHERE \"Item\" != 'DROP;DELETE'", &err));
        QVERIFY(SqlAssistant::validateReadOnlySql("WITH top_items AS (SELECT * FROM \"Inventory\") SELECT * FROM top_items", &err));
        QVERIFY(!SqlAssistant::validateReadOnlySql("DELETE FROM \"Inventory\"", &err));
        QVERIFY(!SqlAssistant::validateReadOnlySql("DROP TABLE \"Inventory\"", &err));
        QVERIFY(!SqlAssistant::validateReadOnlySql("PRAGMA table_info(\"Inventory\")", &err));
        QVERIFY(!SqlAssistant::validateReadOnlySql("SELECT 1; DROP TABLE \"Inventory\"", &err));

        // Execute against a real Backend with Inventory + Customers tables.
        QTemporaryDir dir;
        Backend backend(dir.filePath("ai_sql.sqlite"));
        const int invId = backend.createSampleTable("inventory");
        const int custId = backend.createSampleTable("customers");
        QVERIFY(invId > 0 && custId > 0);
        backend.selectTable(invId);
        const int totalInv = backend.recordCount();
        QVERIFY(totalInv >= 10);

        // Schema preview defaults to only the currently selected table (focused & fast),
        // and includes all tables when aiAllTables is enabled.
        const QString focusedSchema = backend.aiSchemaPreview();
        QVERIFY(focusedSchema.contains("CREATE TABLE \"Inventory\""));
        QVERIFY(!focusedSchema.contains("CREATE TABLE \"Customers\""));
        QVERIFY(focusedSchema.contains("Currently selected table"));

        backend.setAiAllTables(true);
        const QString fullSchema = backend.aiSchemaPreview();
        QVERIFY(fullSchema.contains("CREATE TABLE \"Inventory\""));
        QVERIFY(fullSchema.contains("CREATE TABLE \"Customers\""));
        QVERIFY(fullSchema.indexOf("CREATE TABLE \"Inventory\"") < fullSchema.indexOf("CREATE TABLE \"Customers\""));
        backend.setAiAllTables(false);

        // Regression test: duplicate table names (e.g. two "Inventory" tables alongside
        // "Vinyl Records") must never fail SQLite materialization with "table already exists",
        // and selecting "Vinyl Records" keeps the AI prompt scoped to "Vinyl Records".
        const int invDupId = backend.createSampleTable("inventory");
        const int vinylId = backend.createSampleTable("vinyl_records");
        QVERIFY(invDupId > 0 && vinylId > 0);
        backend.selectTable(vinylId);
        const QString vinylSchema = backend.aiSchemaPreview();
        QVERIFY(vinylSchema.contains("CREATE TABLE \"Vinyl Records\""));
        QVERIFY(!vinylSchema.contains("CREATE TABLE \"Inventory\""));
        backend.setAiAllTables(true);
        const QString allWithDups = backend.aiSchemaPreview();
        QVERIFY(allWithDups.contains("CREATE TABLE \"Vinyl Records\""));
        QVERIFY(allWithDups.contains("CREATE TABLE \"Inventory\""));
        QVERIFY(allWithDups.contains("CREATE TABLE \"Inventory (2)\""));
        backend.setAiAllTables(false);
        QVERIFY(backend.runAiSql("SELECT record_index, \"Album\", \"Price\" FROM \"Vinyl Records\" WHERE \"Price\" > 50"));
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QVERIFY(backend.aiResultRows().size() > 0);
        QCOMPARE(backend.aiMatchedRecordCount(), backend.aiResultRows().size());

        // Regression test: unquoted multi-word table names (like `FROM Vinyl Records`)
        // and snake_case guesses (`FROM vinyl_records`) or backticks are auto-quoted cleanly.
        QVERIFY(backend.runAiSql("SELECT * FROM Vinyl Records WHERE Price > 50"));
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QVERIFY(backend.aiGeneratedSql().contains("\"Vinyl Records\""));
        QVERIFY(backend.aiResultRows().size() > 0);
        QCOMPARE(backend.aiMatchedRecordCount(), backend.aiResultRows().size());

        QVERIFY(backend.runAiSql("SELECT * FROM vinyl_records WHERE Price > 50"));
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QVERIFY(backend.aiGeneratedSql().contains("\"Vinyl Records\""));

        QVERIFY(backend.runAiSql("SELECT * FROM `Vinyl Records` WHERE Price > 50"));
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QVERIFY(backend.aiGeneratedSql().contains("\"Vinyl Records\""));

        // Switching back to Inventory clears previous table's AI result state.
        backend.selectTable(invId);
        QVERIFY(backend.aiGeneratedSql().isEmpty());
        QVERIFY(backend.aiResultRows().isEmpty());

        // Run a manual SQL filtering numeric Euros column with record_index.
        QVERIFY(backend.runAiSql("SELECT record_index, \"Item\", \"Price\" FROM \"Inventory\" WHERE \"Price\" >= 1000 ORDER BY \"Price\" DESC"));
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QVERIFY(backend.aiResultRows().size() > 0);
        QVERIFY(backend.aiResultRows().size() < totalInv);
        QCOMPARE(backend.aiMatchedRecordCount(), backend.aiResultRows().size());

        // Apply matched records to the main table filter, then clear it.
        backend.applyAiResultsToTable();
        QVERIFY(backend.aiFilterActive());
        QVERIFY(backend.hasActiveFilters());
        QCOMPARE(backend.recordCount(), backend.aiMatchedRecordCount());

        backend.clearAiFilter();
        QVERIFY(!backend.aiFilterActive());
        QCOMPARE(backend.recordCount(), totalInv);

        // Aggregation query (GROUP BY / SUM) over computed Formula column works cleanly and does not claim matched record indices.
        QVERIFY(backend.runAiSql("SELECT \"Category\", COUNT(*) AS cnt, ROUND(SUM(\"Total\"), 2) AS total FROM \"Inventory\" GROUP BY \"Category\" ORDER BY total DESC"));
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QVERIFY(backend.aiResultRows().size() >= 2);
        QCOMPARE(backend.aiMatchedRecordCount(), 0);

        // Querying another table (Customers) with YesNo boolean column works and does not falsely match Inventory rows.
        QVERIFY(backend.runAiSql("SELECT record_index, \"Company\" FROM \"Customers\" WHERE \"Active\" = 1"));
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QVERIFY(backend.aiResultRows().size() > 0);
        QCOMPARE(backend.aiMatchedRecordCount(), 0);

        // Blocking mutating SQL sets an error.
        QVERIFY(!backend.runAiSql("DELETE FROM \"Inventory\""));
        QVERIFY(!backend.aiError().isEmpty());
    }

    void sqlAssistantMockLlamaServerAndRepair() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("ai_mock.sqlite"));
        backend.createSampleTable("inventory");

        // In-process mock llama-server implementing /v1/chat/completions.
        QTcpServer mockServer;
        QVERIFY(mockServer.listen(QHostAddress::LocalHost, 0));
        QStringList cannedResponses;
        int requestCount = 0;
        connect(&mockServer, &QTcpServer::newConnection, this, [&]() {
            while (QTcpSocket *sock = mockServer.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [sock, &cannedResponses, &requestCount]() {
                    const QByteArray raw = sock->property("buf").toByteArray() + sock->readAll();
                    sock->setProperty("buf", raw);
                    const int sep = raw.indexOf("\r\n\r\n");
                    if (sep < 0)
                        return;
                    int contentLen = 0;
                    const QList<QByteArray> headers = raw.left(sep).split('\n');
                    for (const QByteArray &h : headers) {
                        if (h.toLower().startsWith("content-length:"))
                            contentLen = h.mid(15).trimmed().toInt();
                    }
                    if (raw.size() < sep + 4 + contentLen)
                        return;

                    const QString replyText = cannedResponses.isEmpty()
                                                  ? QStringLiteral("SELECT COUNT(*) AS n FROM \"Inventory\"")
                                                  : cannedResponses.takeFirst();
                    ++requestCount;
                    QJsonObject msg{{QStringLiteral("role"), QStringLiteral("assistant")},
                                    {QStringLiteral("content"), replyText}};
                    QJsonArray choices;
                    choices.append(QJsonObject{{QStringLiteral("index"), 0},
                                               {QStringLiteral("message"), msg}});
                    const QByteArray jsonBody = QJsonDocument(QJsonObject{{QStringLiteral("choices"), choices}})
                                                    .toJson(QJsonDocument::Compact);
                    const QByteArray http =
                        "HTTP/1.1 200 OK\r\n"
                        "Content-Type: application/json\r\n"
                        "Content-Length: " + QByteArray::number(jsonBody.size()) + "\r\n"
                        "Connection: close\r\n\r\n" + jsonBody;
                    sock->write(http);
                    sock->disconnectFromHost();
                });
            }
        });

        backend.setAiMode("server");
        backend.setAiServerUrl(QStringLiteral("http://127.0.0.1:%1").arg(mockServer.serverPort()));

        // 1. Direct natural-language query succeeds.
        cannedResponses << QStringLiteral("```sql\nSELECT record_index, \"Item\", \"Price\" FROM \"Inventory\" ORDER BY \"Price\" DESC LIMIT 3;\n```");
        backend.runAiPrompt(QStringLiteral("top 3 most expensive items"));
        QTRY_VERIFY_WITH_TIMEOUT(!backend.aiBusy(), 5000);
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QCOMPARE(backend.aiResultRows().size(), 3);
        QCOMPARE(backend.aiMatchedRecordCount(), 3);
        QCOMPARE(requestCount, 1);

        // 2. Automatic 1-turn SQL repair when first generated query has an invalid column.
        cannedResponses << QStringLiteral("SELECT nonexistent_column FROM \"Inventory\"");
        cannedResponses << QStringLiteral("SELECT COUNT(*) AS total_items FROM \"Inventory\"");
        backend.runAiPrompt(QStringLiteral("how many items are there"));
        QTRY_VERIFY_WITH_TIMEOUT(!backend.aiBusy(), 5000);
        QVERIFY2(backend.aiError().isEmpty(), qPrintable(backend.aiError()));
        QCOMPARE(requestCount, 3);
        QCOMPARE(backend.aiResultRows().size(), 1);
    }

    void aiQueryDialogWindowUi() {
        QTemporaryDir dir;
        Translator translator(dir.filePath("language"), ":/i18n");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        FakeFilePicker picker;
        Backend backend(dir.filePath("ai_ui.sqlite"), &picker);
        backend.createSampleTable("inventory");
        const int totalBefore = backend.recordCount();

        QTcpServer mockServer;
        QVERIFY(mockServer.listen(QHostAddress::LocalHost, 0));
        connect(&mockServer, &QTcpServer::newConnection, this, [&]() {
            while (QTcpSocket *sock = mockServer.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [sock]() {
                    const QByteArray raw = sock->property("buf").toByteArray() + sock->readAll();
                    sock->setProperty("buf", raw);
                    const int sep = raw.indexOf("\r\n\r\n");
                    if (sep < 0)
                        return;
                    const QJsonObject msg{{QStringLiteral("role"), QStringLiteral("assistant")},
                                          {QStringLiteral("content"), QStringLiteral("SELECT record_index, \"Item\", \"Price\" FROM \"Inventory\" ORDER BY \"Price\" DESC LIMIT 4")}};
                    QJsonArray choices;
                    choices.append(QJsonObject{{QStringLiteral("index"), 0}, {QStringLiteral("message"), msg}});
                    const QByteArray body = QJsonDocument(QJsonObject{{QStringLiteral("choices"), choices}}).toJson(QJsonDocument::Compact);
                    sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " +
                                QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    sock->disconnectFromHost();
                });
            }
        });

        backend.setAiMode("server");
        backend.setAiServerUrl(QStringLiteral("http://127.0.0.1:%1").arg(mockServer.serverPort()));

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.addImageProvider("aikku", new BlobImageProvider(&backend));
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // Open Ask AI dialog via keyboard shortcut A.
        QTest::keyClick(window, Qt::Key_A);
        QTRY_VERIFY(window->property("aiDialogVisible").toBool());

        // Type prompt and run.
        QQuickItem *promptInput = findVisualItem(window->contentItem(), "aiPromptInput");
        QVERIFY(promptInput != nullptr);
        promptInput->setProperty("text", "top 4 items by price");
        backend.runAiPrompt("top 4 items by price");
        QTRY_VERIFY_WITH_TIMEOUT(!backend.aiBusy() && backend.aiResultRows().size() == 4, 5000);
        QCOMPARE(backend.aiMatchedRecordCount(), 4);

        // Apply AI results as a table filter.
        backend.applyAiResultsToTable();
        QVERIFY(backend.aiFilterActive());
        QCOMPARE(backend.recordCount(), 4);
        QVERIFY(backend.recordCount() < totalBefore);

        // Escape closes the dialog cleanly.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!window->property("aiDialogVisible").toBool());

        // Filter pill is visible in the main window.
        QQuickItem *pill = findVisualItem(window->contentItem(), "aiFilterPill");
        QVERIFY(pill != nullptr && pill->isVisible());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

private:
    static QJsonObject readCatalog(const QString &path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    }
    static QStringList placeholders(const QString &text) {
        static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
        QStringList found;
        for (auto it = placeholder.globalMatch(text); it.hasNext();)
            found << it.next().captured();
        found.sort();
        return found;
    }
    static QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
        QMap<QString, bool> found;
        for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
            QFile file(info.filePath());
            if (!file.open(QIODevice::ReadOnly))
                continue;
            const QString code = QString::fromUtf8(file.readAll());
            qsizetype i = 0;
            auto literal = [&](QString *text) {
                const QChar quote = code[i++];
                for (; i < code.size() && code[i] != quote; ++i) {
                    if (code[i] == '\\' && i + 1 < code.size()) {
                        const QChar escaped = code[++i];
                        const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                        bool hex = false;
                        const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                        if (digits && hex) {
                            *text += QChar(unit);
                            i += digits;
                        } else {
                            *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                        }
                    } else {
                        *text += code[i];
                    }
                }
                ++i;
            };
            auto skipSpace = [&] {
                while (i < code.size() && code[i].isSpace())
                    ++i;
            };
            while (i < code.size()) {
                const QChar c = code[i];
                if (code.mid(i, 2) == "//") {
                    i = code.indexOf('\n', i);
                    if (i < 0)
                        break;
                } else if (code.mid(i, 2) == "/*") {
                    i = code.indexOf("*/", i + 2);
                    if (i < 0)
                        break;
                    i += 2;
                } else if (c == '"' || c == '\'') {
                    QString skipped;
                    literal(&skipped);
                } else if (c.isLetter() || c == '_') {
                    const qsizetype start = i;
                    while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                        ++i;
                    const QString word = code.mid(start, i - start);
                    skipSpace();
                    if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                        continue;
                    ++i;
                    skipSpace();
                    if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                        *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                        continue;
                    }
                    QString text;
                    do {
                        literal(&text);
                        skipSpace();
                    } while (i < code.size() && code[i] == '"');
                    int depth = 0, commas = 0;
                    while (i < code.size()) {
                        const QChar d = code[i];
                        if (d == '"' || d == '\'') {
                            QString skipped;
                            literal(&skipped);
                            continue;
                        }
                        if (d == '(' || d == '[' || d == '{')
                            ++depth;
                        else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                            break;
                        else if (d == ',' && depth == 0)
                            ++commas;
                        ++i;
                    }
                    found[text] = found.value(text) || commas >= 2;
                } else {
                    ++i;
                }
            }
        }
        return found;
    }
    static QQuickItem *findVisualItem(QQuickItem *item, const QString &name) {
        if (!item)
            return nullptr;
        if (item->objectName() == name)
            return item;
        for (QQuickItem *child : item->childItems()) {
            if (QQuickItem *found = findVisualItem(child, name))
                return found;
        }
        return nullptr;
    }
    static void write(const QString &path, const QByteArray &contents) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
    static int lines(const QString &path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
    }
    static QString fakeHyprctl(const QString &directory) {
        const QString command = directory + "/hyprctl";
        write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                           + "/response.json'\n");
        QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return command;
    }
};

QTEST_MAIN(AikkuTests)
#include "aikku-database_tests.moc"
