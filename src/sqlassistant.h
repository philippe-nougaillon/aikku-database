#pragma once

#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>

class QNetworkReply;

class SqlAssistant : public QObject {
    Q_OBJECT

public:
    struct ColumnSpec {
        QString name;
        QString datatype;
        QString items;
        QStringList sampleValues;
    };

    struct RowData {
        int recordIndex = 0;
        QStringList values;
    };

    struct TableData {
        int tableId = 0;
        QString name;
        QList<ColumnSpec> columns;
        QList<RowData> rows;
    };

    struct QueryResult {
        bool ok = false;
        QString sql;
        QString error;
        QStringList columns;
        QList<QStringList> rows;
        int totalRows = 0;
        bool truncated = false;
        QList<int> matchedRecordIndices;
        double elapsedMs = 0.0;
    };

    explicit SqlAssistant(QObject *parent = nullptr);
    ~SqlAssistant() override;

    // Configuration (persisted by Backend in settings.ini).
    QString mode() const { return m_mode; }
    void setMode(const QString &mode);

    QString modelPath() const { return m_modelPath; }
    void setModelPath(const QString &path);

    QString serverUrl() const { return m_serverUrl; }
    void setServerUrl(const QString &url);

    QString llamaBinaryOverride() const { return m_llamaBinaryOverride; }
    void setLlamaBinaryOverride(const QString &path);

    QString resolvedLlamaServerBinary() const;
    QString resolvedLlamaCliBinary() const;
    QStringList availableModels() const { return m_availableModels; }
    void refreshAvailableModels();

    bool isBusy() const { return m_busy; }
    bool isServerRunning() const { return m_serverReady && m_serverProcess && m_serverProcess->state() == QProcess::Running; }
    QString statusMessage() const { return m_statusMessage; }

    // Async Text-to-SQL request.
    void ask(const QString &prompt, const QList<TableData> &tables,
             int currentTableId, const QString &currentTableName,
             bool includeAllTables = false);
    void cancel();
    void stopServer();

    // Blocking helper for headless CLI mode only (never call from GUI).
    QueryResult askBlocking(const QString &prompt, const QList<TableData> &tables,
                            int currentTableId, const QString &currentTableName,
                            bool includeAllTables = false, int timeoutMs = 120000);

    // Pure, testable SQL helpers.
    static QString quoteIdent(const QString &name);
    static QList<TableData> prepareTables(const QList<TableData> &tables,
                                          int currentTableId,
                                          const QString &currentTableName,
                                          bool currentTableOnly = false);
    static QString buildSchemaPrompt(const QList<TableData> &tables,
                                     int currentTableId,
                                     const QString &currentTableName,
                                     bool currentTableOnly = false);
    static QString buildSystemPrompt(const QString &schemaDdl, const QString &currentTableName);
    static QString extractSqlFromResponse(const QString &rawResponse);
    static QString fixUnquotedIdentifiers(const QString &sql, const QList<TableData> &preparedTables);
    static bool validateReadOnlySql(const QString &sql, QString *errorOut = nullptr);
    static QueryResult executeReadOnlySql(const QList<TableData> &tables,
                                          int currentTableId,
                                          const QString &currentTableName,
                                          const QString &sql,
                                          int maxRows = 500);

    static QString findDefaultLlamaServerBinary();
    static QString findDefaultLlamaCliBinary();
    static QStringList discoverModels();
    static QString modelsDirectory();

signals:
    void stateChanged();
    void queryCompleted(const SqlAssistant::QueryResult &result);
    void queryFailed(const QString &error, const QString &generatedSql);

private:
    void setBusyState(bool busy, const QString &status = {});
    void ensureManagedServerAndSend();
    void pollServerHealth();
    void sendChatRequest(const QString &endpointUrl, bool isRepair);
    void runLlamaCliFallback();
    void handleModelTextResponse(const QString &rawText);
    void finishWithError(const QString &error, const QString &generatedSql = {});
    void finishWithSuccess(const QueryResult &result);
    void cleanupActiveRequest();

    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_activeReply;
    QPointer<QNetworkReply> m_healthReply;

    QProcess *m_serverProcess = nullptr;
    QString m_serverModelPath;
    QString m_serverLogTail;
    quint16 m_serverPort = 0;
    bool m_serverReady = false;
    QTimer m_healthTimer;
    int m_healthAttempts = 0;

    QProcess *m_cliProcess = nullptr;

    QString m_mode = QStringLiteral("local"); // "local" or "server"
    QString m_modelPath;
    QString m_serverUrl = QStringLiteral("http://127.0.0.1:8080");
    QString m_llamaBinaryOverride;
    QStringList m_availableModels;

    bool m_busy = false;
    QString m_statusMessage;
    int m_requestGeneration = 0;

    // Active query context (for optional 1-turn SQL repair on syntax/column error).
    QString m_activePrompt;
    QList<TableData> m_activeTables;
    int m_activeCurrentTableId = 0;
    QString m_activeCurrentTable;
    QString m_activeSchemaDdl;
    QString m_lastGeneratedSql;
    QString m_lastSqlError;
    bool m_repairAttempted = false;
};
