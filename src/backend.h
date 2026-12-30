#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QSqlDatabase>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <memory>

#include "dbcrypto.h"
#include "recordprinter.h"
#include "sqlassistant.h"

class FilePicker;
class PrintService;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString databasePath READ databasePath NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseName READ databaseName NOTIFY databaseChanged)
    Q_PROPERTY(int imageGeneration READ imageGeneration NOTIFY databaseChanged)
    Q_PROPERTY(bool encrypted READ isEncrypted NOTIFY securityChanged)
    Q_PROPERTY(bool locked READ isLocked NOTIFY securityChanged)
    Q_PROPERTY(int autoLockMinutes READ autoLockMinutes WRITE setAutoLockMinutes NOTIFY securityChanged)
    Q_PROPERTY(QString lockNotice READ lockNotice NOTIFY securityChanged)
    Q_PROPERTY(QVariantList tables READ tables NOTIFY tablesChanged)
    Q_PROPERTY(int tableCount READ tableCount NOTIFY tablesChanged)
    Q_PROPERTY(int count READ tableCount NOTIFY tablesChanged)
    Q_PROPERTY(int currentTableId READ currentTableId NOTIFY currentTableChanged)
    Q_PROPERTY(QString currentTableName READ currentTableName NOTIFY currentTableChanged)
    Q_PROPERTY(bool currentTableLifo READ currentTableLifo NOTIFY currentTableChanged)
    Q_PROPERTY(QVariantList fields READ fields NOTIFY fieldsChanged)
    Q_PROPERTY(int fieldCount READ fieldCount NOTIFY fieldsChanged)
    Q_PROPERTY(QVariantList filterableFields READ filterableFields NOTIFY fieldsChanged)
    Q_PROPERTY(bool hasFooterRow READ hasFooterRow NOTIFY recordsChanged)
    Q_PROPERTY(QVariantList records READ records NOTIFY recordsChanged)
    Q_PROPERTY(int recordCount READ recordCount NOTIFY recordsChanged)
    Q_PROPERTY(int totalRecordCount READ totalRecordCount NOTIFY recordsChanged)
    Q_PROPERTY(int selectedRowIndex READ selectedRowIndex WRITE setSelectedRowIndex NOTIFY selectedRowIndexChanged)
    Q_PROPERTY(int selectedRecordIndex READ selectedRecordIndex NOTIFY selectedRowIndexChanged)
    Q_PROPERTY(int checkedRecordCount READ checkedRecordCount NOTIFY checkedRecordsChanged)
    Q_PROPERTY(bool allVisibleChecked READ allVisibleChecked NOTIFY checkedRecordsChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filtersChanged)
    Q_PROPERTY(bool hasActiveFilters READ hasActiveFilters NOTIFY filtersChanged)
    Q_PROPERTY(int sortFieldId READ sortFieldId NOTIFY sortChanged)
    Q_PROPERTY(bool sortAscending READ sortAscending NOTIFY sortChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY undoStackChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY undoStackChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY statusChanged)
    Q_PROPERTY(QString noticeMessage READ noticeMessage NOTIFY statusChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString busyMessage READ busyMessage NOTIFY busyChanged)
    Q_PROPERTY(double busyProgress READ busyProgress NOTIFY busyChanged)

    // Local Text-to-SQL (llama.cpp)
    Q_PROPERTY(QString aiMode READ aiMode WRITE setAiMode NOTIFY aiChanged)
    Q_PROPERTY(bool aiAllTables READ aiAllTables WRITE setAiAllTables NOTIFY aiChanged)
    Q_PROPERTY(QString aiModelPath READ aiModelPath WRITE setAiModelPath NOTIFY aiChanged)
    Q_PROPERTY(QString aiModelName READ aiModelName NOTIFY aiChanged)
    Q_PROPERTY(QString aiServerUrl READ aiServerUrl WRITE setAiServerUrl NOTIFY aiChanged)
    Q_PROPERTY(QStringList aiAvailableModels READ aiAvailableModels NOTIFY aiChanged)
    Q_PROPERTY(bool aiLlamaAvailable READ aiLlamaAvailable NOTIFY aiChanged)
    Q_PROPERTY(QString aiLlamaBinary READ aiLlamaBinary NOTIFY aiChanged)
    Q_PROPERTY(bool aiServerRunning READ aiServerRunning NOTIFY aiChanged)
    Q_PROPERTY(bool aiBusy READ aiBusy NOTIFY aiChanged)
    Q_PROPERTY(QString aiStatusMessage READ aiStatusMessage NOTIFY aiChanged)
    Q_PROPERTY(QString aiPrompt READ aiPrompt NOTIFY aiChanged)
    Q_PROPERTY(QString aiGeneratedSql READ aiGeneratedSql NOTIFY aiChanged)
    Q_PROPERTY(QString aiError READ aiError NOTIFY aiChanged)
    Q_PROPERTY(QStringList aiResultColumns READ aiResultColumns NOTIFY aiChanged)
    Q_PROPERTY(QVariantList aiResultRows READ aiResultRows NOTIFY aiChanged)
    Q_PROPERTY(int aiResultTotalRows READ aiResultTotalRows NOTIFY aiChanged)
    Q_PROPERTY(bool aiResultTruncated READ aiResultTruncated NOTIFY aiChanged)
    Q_PROPERTY(double aiResultElapsedMs READ aiResultElapsedMs NOTIFY aiChanged)
    Q_PROPERTY(int aiMatchedRecordCount READ aiMatchedRecordCount NOTIFY aiChanged)
    Q_PROPERTY(bool aiFilterActive READ aiFilterActive NOTIFY filtersChanged)
    Q_PROPERTY(int aiFilterCount READ aiFilterCount NOTIFY filtersChanged)
    Q_PROPERTY(QString aiFilterLabel READ aiFilterLabel NOTIFY filtersChanged)

public:
    explicit Backend(const QString &databasePath = {}, FilePicker *filePicker = nullptr,
                     PrintService *printService = nullptr, QObject *parent = nullptr);
    ~Backend() override;

    QString databasePath() const { return m_databasePath; }
    QString databaseName() const;
    int imageGeneration() const { return m_imageGeneration; }
    QString threadSafeDatabasePath() const;
    bool isEncrypted() const { return m_isEncrypted; }
    bool isLocked() const { return m_locked; }
    int autoLockMinutes() const { return m_autoLockMinutes; }
    void setAutoLockMinutes(int minutes);
    QString lockNotice() const { return m_lockNotice; }
    void setAutoLockTimeoutMsForTest(int ms);
    QVariantList tables() const { return m_tables; }
    int tableCount() const { return m_tables.size(); }
    int count() const { return m_tables.size(); }
    int currentTableId() const { return m_currentTableId; }
    QString currentTableName() const { return m_currentTableName; }
    bool currentTableLifo() const { return m_currentTableLifo; }

    QVariantList fields() const { return m_fields; }
    int fieldCount() const { return m_fields.size(); }
    QVariantList filterableFields() const;
    bool hasFooterRow() const { return m_hasFooterRow; }

    QVariantList records() const { return m_records; }
    int recordCount() const { return m_records.size(); }
    int totalRecordCount() const { return m_totalRecordCount; }

    int selectedRowIndex() const { return m_selectedRowIndex; }
    void setSelectedRowIndex(int index);
    int selectedRecordIndex() const;
    int checkedRecordCount() const;
    bool allVisibleChecked() const;

    QString searchText() const { return m_searchText; }
    void setSearchText(const QString &text);
    bool hasActiveFilters() const;

    int sortFieldId() const { return m_sortFieldId; }
    bool sortAscending() const { return m_sortAscending; }

    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }

    QString errorMessage() const { return m_errorMessage; }
    QString noticeMessage() const { return m_noticeMessage; }
    bool busy() const { return m_busy; }
    QString busyMessage() const { return m_busyMessage; }
    double busyProgress() const { return m_busyProgress; }

    // Text-to-SQL (llama.cpp) accessors
    QString aiMode() const { return m_sqlAssistant.mode(); }
    void setAiMode(const QString &mode);
    bool aiAllTables() const { return m_aiAllTables; }
    void setAiAllTables(bool allTables);
    QString aiModelPath() const { return m_sqlAssistant.modelPath(); }
    void setAiModelPath(const QString &path);
    QString aiModelName() const;
    QString aiServerUrl() const { return m_sqlAssistant.serverUrl(); }
    void setAiServerUrl(const QString &url);
    QStringList aiAvailableModels() const { return m_sqlAssistant.availableModels(); }
    bool aiLlamaAvailable() const;
    QString aiLlamaBinary() const;
    bool aiServerRunning() const { return m_sqlAssistant.isServerRunning(); }
    bool aiBusy() const { return m_sqlAssistant.isBusy(); }
    QString aiStatusMessage() const { return m_sqlAssistant.statusMessage(); }
    QString aiPrompt() const { return m_aiPrompt; }
    QString aiGeneratedSql() const { return m_aiGeneratedSql; }
    QString aiError() const { return m_aiError; }
    QStringList aiResultColumns() const { return m_aiResultColumns; }
    QVariantList aiResultRows() const { return m_aiResultRows; }
    int aiResultTotalRows() const { return m_aiResultTotalRows; }
    bool aiResultTruncated() const { return m_aiResultTruncated; }
    double aiResultElapsedMs() const { return m_aiResultElapsedMs; }
    int aiMatchedRecordCount() const { return m_aiMatchedRecordIndices.size(); }
    bool aiFilterActive() const { return m_aiFilterActive; }
    int aiFilterCount() const { return m_aiFilterRecordIndices.size(); }
    QString aiFilterLabel() const { return m_aiFilterLabel; }
    void setAiLlamaBinaryForTest(const QString &path);

    Q_INVOKABLE void primaryAction();

    // Table management
    Q_INVOKABLE int createTable(const QString &name, bool lifo = true);
    Q_INVOKABLE bool updateTable(int tableId, const QString &name, bool lifo);
    Q_INVOKABLE bool deleteTable(int tableId);
    Q_INVOKABLE void selectTable(int tableId);
    Q_INVOKABLE void selectTableByIndex(int index);
    Q_INVOKABLE int createSampleTable(const QString &preset = QStringLiteral("inventory"));
    Q_INVOKABLE void createSampleTableAsync(const QString &preset = QStringLiteral("inventory"));

    // Field (attribute) management
    Q_INVOKABLE int addField(const QString &name, const QString &datatype,
                             const QString &items = {}, bool obligatoire = false,
                             bool filtre = false, const QString &operation = {},
                             const QString &description = {});
    Q_INVOKABLE bool updateField(int fieldId, const QString &name, const QString &datatype,
                                 const QString &items = {}, bool obligatoire = false,
                                 bool filtre = false, const QString &operation = {},
                                 const QString &description = {});
    Q_INVOKABLE bool deleteField(int fieldId);
    Q_INVOKABLE bool moveField(int fieldId, int delta);
    Q_INVOKABLE QVariantMap fieldDetails(int fieldId) const;

    // Record (row) management & multi-selection
    Q_INVOKABLE int saveRecord(int recordIndex, const QVariantMap &fieldValues);
    Q_INVOKABLE bool deleteRecord(int recordIndex);
    Q_INVOKABLE QVariantMap recordValues(int recordIndex) const;
    Q_INVOKABLE bool isRecordChecked(int recordIndex) const;
    Q_INVOKABLE void toggleRecordChecked(int recordIndex);
    Q_INVOKABLE void setRecordChecked(int recordIndex, bool checked);
    Q_INVOKABLE void toggleAllVisibleChecked();
    Q_INVOKABLE void clearCheckedRecords();

    // Printing & PDF export
    Q_INVOKABLE QString defaultPaperSize() const;
    Q_INVOKABLE bool exportPrintPdf(const QString &filePath, const QString &scope,
                                    const QString &layoutMode, const QString &orientation,
                                    const QString &paperSize, bool includeImages,
                                    bool includeFooter, bool includeRecordNumbers,
                                    const QColor &accentColor);
    Q_INVOKABLE void savePrintPdfDialog(const QString &scope, const QString &layoutMode,
                                        const QString &orientation, const QString &paperSize,
                                        bool includeImages, bool includeFooter,
                                        bool includeRecordNumbers, const QColor &accentColor);
    Q_INVOKABLE void printRecordsDialog(const QString &scope, const QString &layoutMode,
                                        const QString &orientation, const QString &paperSize,
                                        bool includeImages, bool includeFooter,
                                        bool includeRecordNumbers, const QColor &accentColor);
    RecordPrinter::PrintJob buildPrintJob(const QString &scope, bool includeImages) const;
    static RecordPrinter::PrintOptions makePrintOptions(const QString &layoutMode,
                                                        const QString &orientation,
                                                        const QString &paperSize,
                                                        bool includeImages,
                                                        bool includeFooter,
                                                        bool includeRecordNumbers,
                                                        const QColor &accentColor);

    // Filtering and sorting
    Q_INVOKABLE void setFieldFilter(int fieldId, const QString &value);
    Q_INVOKABLE QString fieldFilter(int fieldId) const;
    Q_INVOKABLE void setDateFilter(int fieldId, const QString &startDate, const QString &endDate);
    Q_INVOKABLE QString dateFilterStart(int fieldId) const;
    Q_INVOKABLE QString dateFilterEnd(int fieldId) const;
    Q_INVOKABLE void clearFilters();
    Q_INVOKABLE void toggleSort(int fieldId);

    // CSV import/export and SQLite database switching
    Q_INVOKABLE bool openDatabaseFile(const QString &filePath);
    Q_INVOKABLE void openDatabaseDialog();
    Q_INVOKABLE bool importCsvFile(const QString &filePath, int targetTableId = 0, const QString &separator = ",");
    Q_INVOKABLE void importCsvDialog(int targetTableId = 0);
    Q_INVOKABLE bool exportCsvFile(const QString &filePath);
    Q_INVOKABLE void exportCsvDialog();
    Q_INVOKABLE bool handleDroppedUrls(const QList<QUrl> &urls);

    // Embedded image & file blobs
    Q_INVOKABLE void pickImageDialog(int fieldId);
    Q_INVOKABLE QString importImageFile(const QString &filePath);
    Q_INVOKABLE QString importImageUrl(const QUrl &url);
    Q_INVOKABLE void pickFileDialog(int fieldId);
    Q_INVOKABLE QString importAttachmentFile(const QString &filePath);
    Q_INVOKABLE QString importAttachmentUrl(const QUrl &url);
    Q_INVOKABLE QString extractBlobToTempFile(const QString &rawValue);
    Q_INVOKABLE bool openBlobAttachment(const QString &rawValue);
    Q_INVOKABLE bool saveBlobToFile(const QString &rawValue, const QString &destPath);
    Q_INVOKABLE void saveBlobDialog(const QString &rawValue);
    Q_INVOKABLE QString imageUrl(const QString &rawValue) const;
    Q_INVOKABLE QVariantMap blobInfo(const QString &rawValue) const;
    QImage loadBlobImage(int blobId) const;
    static QImage loadBlobImageFromFile(const QString &dbPath, int blobId);
    static int parseBlobId(const QString &rawValue);
    static QString formatByteSize(qint64 bytes);

    // Undo and redo
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void clearMessages();

    // Password protection, locking, and idle auto-lock
    Q_INVOKABLE bool unlock(const QString &password);
    Q_INVOKABLE void lock();
    Q_INVOKABLE bool setPassword(const QString &newPassword);
    Q_INVOKABLE bool changePassword(const QString &currentPassword, const QString &newPassword);
    Q_INVOKABLE bool removePassword(const QString &currentPassword);
    Q_INVOKABLE void resetIdleTimer();

    // Text-to-SQL (llama.cpp) actions
    Q_INVOKABLE void runAiPrompt(const QString &prompt);
    Q_INVOKABLE bool runAiSql(const QString &sql);
    Q_INVOKABLE void cancelAiQuery();
    Q_INVOKABLE void stopAiServer();
    Q_INVOKABLE void refreshAiModels();
    Q_INVOKABLE void pickAiModelDialog();
    Q_INVOKABLE void clearAiResult();
    Q_INVOKABLE void applyAiResultsToTable();
    Q_INVOKABLE void clearAiFilter();
    Q_INVOKABLE bool jumpToRecord(int recordIndex);
    Q_INVOKABLE QString aiSchemaPreview() const;
    Q_INVOKABLE void copyToClipboard(const QString &text) const;
    SqlAssistant::QueryResult runSqlBlocking(const QString &sql);
    SqlAssistant::QueryResult askAiBlocking(const QString &prompt, bool allTables = false, int timeoutMs = 120000);

    // Static helpers matching Aikku Access domain rules
    static QString detectDatatype(const QString &sample);
    static QString evaluateFormula(const QString &formulaExpr,
                                   const QHash<QString, QString> &fieldNameToValue,
                                   bool *okOut = nullptr);
    static QString statusBadgeColor(const QString &colorName);
    static QList<QStringList> parseCsv(const QString &content, QChar separator = ',');

signals:
    void databaseChanged();
    void securityChanged();
    void tablesChanged();
    void currentTableChanged();
    void fieldsChanged();
    void recordsChanged();
    void selectedRowIndexChanged();
    void checkedRecordsChanged();
    void filtersChanged();
    void sortChanged();
    void undoStackChanged();
    void statusChanged();
    void busyChanged();
    void aiChanged();
    void imagePicked(int fieldId, const QString &blobRef);
    void filePicked(int fieldId, const QString &blobRef);

private:
    struct TableRow {
        int id = 0;
        QString name;
        bool lifo = true;
        int recordIndex = 0;
        QString createdAt;
        QString updatedAt;
    };

    struct FieldRow {
        int id = 0;
        int tableId = 0;
        QString name;
        QString datatype;
        QString items;
        bool filtre = false;
        bool obligatoire = false;
        int rowOrder = 0;
        QString operation;
        QString description;
    };

    struct ValueRow {
        int id = 0;
        int fieldId = 0;
        int recordIndex = 0;
        QString data;
        QString oldValue;
        QString createdAt;
        QString updatedAt;
    };

    struct Snapshot {
        QList<TableRow> tables;
        QList<FieldRow> fields;
        QList<ValueRow> values;
        int currentTableId = 0;
    };

    bool initDatabase(const QString &path);
    bool openAndEnsureSchema(const QString &sqlitePath);
    void closeSqliteConnection();
    void wipeWorkingFiles();
    bool createWorkingCopy(const QByteArray &sqliteBytes, QString *workingPathOut);
    bool persistEncryptedDatabase();
    void clearInMemoryData();
    void updateIdleTimer();
    void onIdleTimeout();
    void reloadAll();
    void reloadTables();
    void reloadFieldsAndRecords();
    Snapshot captureSnapshot() const;
    bool restoreSnapshot(const Snapshot &snapshot);
    void pushUndoSnapshot();
    void setError(const QString &message);
    void setNotice(const QString &message);
    void setBusy(bool busy, const QString &message = {}, double progress = -1.0);
    bool validateFieldOptions(const QString &datatype, const QString &items, QString *errorOut) const;
    QList<SqlAssistant::TableData> buildRelationalSnapshot() const;
    void applyQueryResult(const SqlAssistant::QueryResult &res);
    void saveAiSettings() const;

    QString m_connectionName;
    mutable QMutex m_dbPathMutex;
    QString m_databasePath;
    QString m_workingDbPath;
    std::unique_ptr<QTemporaryDir> m_workingDir;
    QStringList m_extractedTempFiles;
    DbCrypto::KeyMaterial m_keyMaterial;
    bool m_isEncrypted = false;
    bool m_locked = false;
    int m_autoLockMinutes = 5;
    int m_autoLockTimeoutMsOverride = 0;
    QString m_lockNotice;
    QTimer m_idleTimer;
    QElapsedTimer m_lastActivityClock;
    int m_imageGeneration = 0;
    FilePicker *m_filePicker = nullptr;
    PrintService *m_printService = nullptr;
    int m_pendingImportTableId = 0;
    int m_pendingImageFieldId = 0;
    int m_pendingFileFieldId = 0;
    QString m_pendingSaveBlobRef;
    QString m_pendingPdfScope;
    RecordPrinter::PrintOptions m_pendingPdfOptions;

    QVariantList m_tables;
    int m_currentTableId = 0;
    QString m_currentTableName;
    bool m_currentTableLifo = true;

    QVariantList m_fields;
    bool m_hasFooterRow = false;
    QVariantList m_records;
    int m_totalRecordCount = 0;
    int m_selectedRowIndex = -1;
    QSet<int> m_checkedRecordIndices;

    QString m_searchText;
    QHash<int, QString> m_fieldFilters;
    QHash<int, QPair<QString, QString>> m_dateFilters;

    int m_sortFieldId = 0;
    bool m_sortAscending = false;

    QList<Snapshot> m_undoStack;
    QList<Snapshot> m_redoStack;

    QString m_errorMessage;
    QString m_noticeMessage;
    bool m_busy = false;
    QString m_busyMessage;
    double m_busyProgress = -1.0;

    SqlAssistant m_sqlAssistant;
    bool m_aiAllTables = false;
    QString m_aiPrompt;
    QString m_aiGeneratedSql;
    QString m_aiError;
    QStringList m_aiResultColumns;
    QVariantList m_aiResultRows;
    int m_aiResultTotalRows = 0;
    bool m_aiResultTruncated = false;
    double m_aiResultElapsedMs = 0.0;
    QList<int> m_aiMatchedRecordIndices;
    bool m_aiFilterActive = false;
    QSet<int> m_aiFilterRecordIndices;
    QString m_aiFilterLabel;
};
