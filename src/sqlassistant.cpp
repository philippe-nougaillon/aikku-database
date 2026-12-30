#include "sqlassistant.h"

#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QTcpServer>
#include <QThread>
#include <QUrl>
#include <atomic>

namespace {
std::atomic<int> s_memDbCounter{0};

constexpr int kMaxHealthAttempts = 240; // 240 * 250 ms = 60 seconds
constexpr int kHealthPollMs = 250;
constexpr int kHttpTimeoutMs = 120000;

bool parseDoubleFlexibleSql(const QString &text, double *out = nullptr) {
    QString cleaned = text.trimmed();
    if (cleaned.isEmpty())
        return false;
    cleaned.replace(QLatin1Char(','), QLatin1Char('.'));
    cleaned.remove(QStringLiteral("€")).remove(QLatin1Char(' '));
    bool ok = false;
    const double val = cleaned.toDouble(&ok);
    if (ok && out)
        *out = val;
    return ok;
}

QString findExecutableInPaths(const QStringList &names) {
    for (const QString &name : names) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty())
            return found;
        const QStringList extraDirs = {
            QStringLiteral("/app/bin"),
            QDir::homePath() + QStringLiteral("/.local/bin"),
            QStringLiteral("/usr/bin"),
            QStringLiteral("/usr/local/bin"),
        };
        for (const QString &dir : extraDirs) {
            const QString candidate = dir + QLatin1Char('/') + name;
            const QFileInfo fi(candidate);
            if (fi.exists() && fi.isExecutable() && fi.isFile())
                return fi.absoluteFilePath();
        }
    }
    return {};
}

quint16 pickFreeLoopbackPort() {
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0))
        return 0;
    const quint16 port = probe.serverPort();
    probe.close();
    return port;
}

QString normalizeServerBaseUrl(const QString &raw) {
    QString u = raw.trimmed();
    if (u.isEmpty())
        u = QStringLiteral("http://127.0.0.1:8080");
    if (!u.startsWith(QLatin1String("http://"), Qt::CaseInsensitive) &&
        !u.startsWith(QLatin1String("https://"), Qt::CaseInsensitive)) {
        u = QStringLiteral("http://") + u;
    }
    while (u.endsWith(QLatin1Char('/')))
        u.chop(1);
    return u;
}

// Tokenizes SQL outside comments and quoted literals into uppercase identifier/keyword tokens
// and detects any embedded statement-separating semicolons.
void scanSqlTokens(const QString &sql, QStringList *keywordsOut, bool *hasMultipleStatementsOut) {
    QStringList tokens;
    bool sawSemicolon = false;
    bool hasTokenAfterSemicolon = false;

    const int n = sql.size();
    int i = 0;
    while (i < n) {
        const QChar c = sql.at(i);

        if (c.isSpace()) {
            ++i;
            continue;
        }
        // Line comment: -- ... \n
        if (c == QLatin1Char('-') && i + 1 < n && sql.at(i + 1) == QLatin1Char('-')) {
            i += 2;
            while (i < n && sql.at(i) != QLatin1Char('\n'))
                ++i;
            continue;
        }
        // Block comment: /* ... */
        if (c == QLatin1Char('/') && i + 1 < n && sql.at(i + 1) == QLatin1Char('*')) {
            i += 2;
            while (i + 1 < n && !(sql.at(i) == QLatin1Char('*') && sql.at(i + 1) == QLatin1Char('/')))
                ++i;
            i = qMin(n, i + 2);
            continue;
        }
        // Single-quoted string literal
        if (c == QLatin1Char('\'')) {
            if (sawSemicolon)
                hasTokenAfterSemicolon = true;
            ++i;
            while (i < n) {
                if (sql.at(i) == QLatin1Char('\'')) {
                    if (i + 1 < n && sql.at(i + 1) == QLatin1Char('\'')) {
                        i += 2;
                        continue;
                    }
                    ++i;
                    break;
                }
                ++i;
            }
            continue;
        }
        // Double-quoted identifier
        if (c == QLatin1Char('"')) {
            if (sawSemicolon)
                hasTokenAfterSemicolon = true;
            ++i;
            while (i < n) {
                if (sql.at(i) == QLatin1Char('"')) {
                    if (i + 1 < n && sql.at(i + 1) == QLatin1Char('"')) {
                        i += 2;
                        continue;
                    }
                    ++i;
                    break;
                }
                ++i;
            }
            continue;
        }
        // Backtick or bracket quoted identifier
        if (c == QLatin1Char('`') || c == QLatin1Char('[')) {
            if (sawSemicolon)
                hasTokenAfterSemicolon = true;
            const QChar closing = (c == QLatin1Char('[')) ? QLatin1Char(']') : QLatin1Char('`');
            ++i;
            while (i < n && sql.at(i) != closing)
                ++i;
            if (i < n)
                ++i;
            continue;
        }
        if (c == QLatin1Char(';')) {
            sawSemicolon = true;
            ++i;
            continue;
        }
        if (sawSemicolon)
            hasTokenAfterSemicolon = true;

        if (c.isLetter() || c == QLatin1Char('_')) {
            const int start = i;
            while (i < n && (sql.at(i).isLetterOrNumber() || sql.at(i) == QLatin1Char('_')))
                ++i;
            tokens.append(sql.mid(start, i - start).toUpper());
            continue;
        }
        ++i;
    }

    if (keywordsOut)
        *keywordsOut = tokens;
    if (hasMultipleStatementsOut)
        *hasMultipleStatementsOut = hasTokenAfterSemicolon;
}

QString sqlColumnType(const QString &datatype) {
    if (datatype == QLatin1String("Number") ||
        datatype == QLatin1String("Euros") ||
        datatype == QLatin1String("Formula")) {
        return QStringLiteral("REAL");
    }
    if (datatype == QLatin1String("Stars") || datatype == QLatin1String("YesNo"))
        return QStringLiteral("INTEGER");
    return QStringLiteral("TEXT");
}

QString escapeSingleQuoted(const QString &s) {
    QString out = s;
    out.replace(QLatin1Char('\''), QStringLiteral("''"));
    return out;
}
} // namespace

SqlAssistant::SqlAssistant(QObject *parent) : QObject(parent) {
    m_healthTimer.setSingleShot(true);
    connect(&m_healthTimer, &QTimer::timeout, this, &SqlAssistant::pollServerHealth);
    refreshAvailableModels();
}

SqlAssistant::~SqlAssistant() {
    cleanupActiveRequest();
    stopServer();
}

void SqlAssistant::setMode(const QString &mode) {
    const QString normalized = (mode == QLatin1String("server"))
                                   ? QStringLiteral("server")
                                   : QStringLiteral("local");
    if (m_mode == normalized)
        return;
    m_mode = normalized;
    emit stateChanged();
}

void SqlAssistant::setModelPath(const QString &path) {
    const QString trimmed = path.trimmed();
    if (m_modelPath == trimmed)
        return;
    m_modelPath = trimmed;
    if (m_serverProcess && m_serverModelPath != m_modelPath)
        stopServer();
    emit stateChanged();
}

void SqlAssistant::setServerUrl(const QString &url) {
    const QString normalized = url.trimmed().isEmpty()
                                   ? QStringLiteral("http://127.0.0.1:8080")
                                   : url.trimmed();
    if (m_serverUrl == normalized)
        return;
    m_serverUrl = normalized;
    emit stateChanged();
}

void SqlAssistant::setLlamaBinaryOverride(const QString &path) {
    const QString trimmed = path.trimmed();
    if (m_llamaBinaryOverride == trimmed)
        return;
    m_llamaBinaryOverride = trimmed;
    stopServer();
    emit stateChanged();
}

QString SqlAssistant::resolvedLlamaServerBinary() const {
    if (!m_llamaBinaryOverride.isEmpty()) {
        const QFileInfo fi(m_llamaBinaryOverride);
        if (fi.exists() && fi.isExecutable() && fi.isFile() &&
            !fi.fileName().contains(QLatin1String("llama-cli"), Qt::CaseInsensitive)) {
            return fi.absoluteFilePath();
        }
    }
    return findDefaultLlamaServerBinary();
}

QString SqlAssistant::resolvedLlamaCliBinary() const {
    if (!m_llamaBinaryOverride.isEmpty()) {
        const QFileInfo fi(m_llamaBinaryOverride);
        if (fi.exists() && fi.isExecutable() && fi.isFile() &&
            fi.fileName().contains(QLatin1String("llama-cli"), Qt::CaseInsensitive)) {
            return fi.absoluteFilePath();
        }
    }
    return findDefaultLlamaCliBinary();
}

void SqlAssistant::refreshAvailableModels() {
    m_availableModels = discoverModels();
    if (m_modelPath.isEmpty() && !m_availableModels.isEmpty())
        m_modelPath = m_availableModels.constFirst();
    emit stateChanged();
}

QString SqlAssistant::modelsDirectory() {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!dataDir.isEmpty())
        return dataDir + QStringLiteral("/models");
    return QDir::homePath() + QStringLiteral("/.local/share/aikku-database/models");
}

QStringList SqlAssistant::discoverModels() {
    const QStringList searchDirs = {
        modelsDirectory(),
        QDir::homePath() + QStringLiteral("/.local/share/aikku-database/models"),
        QDir::homePath() + QStringLiteral("/.cache/llama.cpp"),
        QDir::homePath() + QStringLiteral("/Models"),
    };
    QSet<QString> seen;
    QStringList results;
    for (const QString &dirPath : searchDirs) {
        const QDir dir(dirPath);
        if (!dir.exists())
            continue;
        const QFileInfoList entries = dir.entryInfoList(
            {QStringLiteral("*.gguf")}, QDir::Files | QDir::Readable, QDir::Name);
        for (const QFileInfo &fi : entries) {
            const QString abs = fi.canonicalFilePath().isEmpty()
                                    ? fi.absoluteFilePath()
                                    : fi.canonicalFilePath();
            if (!seen.contains(abs)) {
                seen.insert(abs);
                results.append(abs);
            }
        }
    }
    return results;
}

QString SqlAssistant::findDefaultLlamaServerBinary() {
    return findExecutableInPaths({QStringLiteral("llama-server")});
}

QString SqlAssistant::findDefaultLlamaCliBinary() {
    return findExecutableInPaths({QStringLiteral("llama-cli"), QStringLiteral("llama-completion")});
}

QString SqlAssistant::quoteIdent(const QString &name) {
    QString escaped = name;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QList<SqlAssistant::TableData> SqlAssistant::prepareTables(const QList<TableData> &tables,
                                                           int currentTableId,
                                                           const QString &currentTableName,
                                                           bool currentTableOnly) {
    if (tables.isEmpty())
        return {};

    // Locate the active table first (preferring exact tableId so duplicate names
    // never shadow the table the user is currently viewing).
    int activeIdx = -1;
    if (currentTableId > 0) {
        for (int i = 0; i < tables.size(); ++i) {
            if (tables.at(i).tableId == currentTableId) {
                activeIdx = i;
                break;
            }
        }
    }
    if (activeIdx < 0 && !currentTableName.isEmpty()) {
        for (int i = 0; i < tables.size(); ++i) {
            if (tables.at(i).name.compare(currentTableName, Qt::CaseInsensitive) == 0) {
                activeIdx = i;
                break;
            }
        }
    }

    // Build ordered list with the active table first.
    QList<TableData> ordered;
    ordered.reserve(tables.size());
    if (activeIdx >= 0)
        ordered.append(tables.at(activeIdx));

    if (currentTableOnly && activeIdx >= 0) {
        // Also include any tables directly referenced by Relation fields on the active table.
        QSet<QString> relatedLower;
        for (const ColumnSpec &col : tables.at(activeIdx).columns) {
            if (col.datatype == QLatin1String("Relation")) {
                const int colon = col.items.indexOf(QLatin1Char(':'));
                const QString target = (colon >= 0 ? col.items.left(colon) : col.items).trimmed().toLower();
                if (!target.isEmpty())
                    relatedLower.insert(target);
            }
        }
        if (!relatedLower.isEmpty()) {
            for (int i = 0; i < tables.size(); ++i) {
                if (i == activeIdx)
                    continue;
                if (relatedLower.contains(tables.at(i).name.trimmed().toLower()))
                    ordered.append(tables.at(i));
            }
        }
    } else {
        for (int i = 0; i < tables.size(); ++i) {
            if (i != activeIdx)
                ordered.append(tables.at(i));
        }
    }

    // Guarantee unique case-insensitive table names and column names so SQLite
    // CREATE TABLE can never fail on duplicate user-created names.
    QSet<QString> usedTables;
    for (TableData &t : ordered) {
        QString baseName = t.name.trimmed();
        if (baseName.isEmpty())
            baseName = QStringLiteral("Table");
        QString candidate = baseName;
        int suffix = 2;
        while (usedTables.contains(candidate.toLower()))
            candidate = QStringLiteral("%1 (%2)").arg(baseName).arg(suffix++);
        usedTables.insert(candidate.toLower());
        t.name = candidate;

        QSet<QString> usedCols;
        usedCols.insert(QStringLiteral("record_index"));
        for (ColumnSpec &col : t.columns) {
            QString colBase = col.name.trimmed();
            if (colBase.isEmpty())
                colBase = QStringLiteral("Column");
            QString colCand = colBase;
            int colSuffix = 2;
            while (usedCols.contains(colCand.toLower()))
                colCand = QStringLiteral("%1 (%2)").arg(colBase).arg(colSuffix++);
            usedCols.insert(colCand.toLower());
            col.name = colCand;
        }
    }

    return ordered;
}

QString SqlAssistant::buildSchemaPrompt(const QList<TableData> &tables,
                                        int currentTableId,
                                        const QString &currentTableName,
                                        bool currentTableOnly) {
    const QList<TableData> prepared = prepareTables(tables, currentTableId, currentTableName, currentTableOnly);
    QString out;
    for (int idx = 0; idx < prepared.size(); ++idx) {
        const TableData &t = prepared.at(idx);
        const bool isActive = (currentTableId > 0 && t.tableId == currentTableId) ||
                              (currentTableId <= 0 && !currentTableName.isEmpty() &&
                               t.name.compare(currentTableName, Qt::CaseInsensitive) == 0);
        if (isActive) {
            out += QStringLiteral("-- Currently selected table (%1 rows)\n").arg(t.rows.size());
        } else {
            out += QStringLiteral("-- Table (%1 rows)\n").arg(t.rows.size());
        }
        out += QStringLiteral("CREATE TABLE %1 (\n").arg(quoteIdent(t.name));
        out += QStringLiteral("  record_index INTEGER PRIMARY KEY");
        for (const ColumnSpec &col : t.columns) {
            out += QStringLiteral(",\n  %1 %2").arg(quoteIdent(col.name), sqlColumnType(col.datatype));
            QStringList hints;
            if (col.datatype == QLatin1String("Euros"))
                hints << QStringLiteral("Euros, numeric");
            else if (col.datatype == QLatin1String("YesNo"))
                hints << QStringLiteral("boolean: 1 = Yes, 0 = No");
            else if (col.datatype == QLatin1String("Stars"))
                hints << QStringLiteral("rating 1-5");
            else if (col.datatype == QLatin1String("Date"))
                hints << QStringLiteral("ISO date YYYY-MM-DD");
            else if (col.datatype == QLatin1String("Image") || col.datatype == QLatin1String("File"))
                hints << QStringLiteral("filename");
            else if (col.datatype == QLatin1String("Formula") && !col.items.isEmpty())
                hints << QStringLiteral("computed %1").arg(col.items);
            else if (col.datatype == QLatin1String("Relation") && !col.items.isEmpty())
                hints << QStringLiteral("relates to %1").arg(col.items);

            if (!col.sampleValues.isEmpty()) {
                QStringList quotedSamples;
                const int limit = qMin(5, col.sampleValues.size());
                for (int i = 0; i < limit; ++i)
                    quotedSamples << QStringLiteral("'%1'").arg(escapeSingleQuoted(col.sampleValues.at(i).left(32)));
                hints << QStringLiteral("e.g. %1").arg(quotedSamples.join(QStringLiteral(", ")));
            }
            if (!hints.isEmpty())
                out += QStringLiteral(" -- %1").arg(hints.join(QStringLiteral("; ")));
        }
        out += QStringLiteral("\n);\n\n");
    }
    return out.trimmed();
}

QString SqlAssistant::buildSystemPrompt(const QString &schemaDdl, const QString &currentTableName) {
    QString sys;
    sys += QStringLiteral(
        "Translate the user's question into ONE read-only SQLite SELECT query for the schema below.\n"
        "Rules:\n"
        "1. Output ONLY the SQL query. No explanation, no markdown fences, no extra text.\n"
        "2. Use ONLY SELECT or WITH ... SELECT. Never modify data.\n"
        "3. Wrap table and column names with spaces or special characters in double quotes.\n"
        "4. Query ONLY tables present in the schema");
    if (!currentTableName.isEmpty())
        sys += QStringLiteral(" (active table: %1)").arg(quoteIdent(currentTableName));
    sys += QStringLiteral(
        ".\n"
        "5. For row lookups, return SELECT * (or include record_index first). For totals, averages, or counts, use SUM/AVG/COUNT and GROUP BY.\n"
        "6. For case-insensitive text matching use LOWER(col) LIKE '%term%'. For Yes/No columns use 1 (Yes) or 0 (No). Compare numeric/Euros columns as numbers without €.\n\n"
        "Schema:\n");
    sys += schemaDdl;
    return sys;
}

QString SqlAssistant::fixUnquotedIdentifiers(const QString &sql, const QList<TableData> &preparedTables) {
    if (sql.trimmed().isEmpty() || preparedTables.isEmpty())
        return sql;

    // Collect every known identifier (table names & column names) along with
    // multi-word and snake_case variants so unquoted identifiers like
    // `FROM Vinyl Records` or `FROM vinyl_records` or `ORDER BY Annual Value`
    // are safely rewritten to valid double-quoted SQLite identifiers.
    struct IdentRule {
        QString pattern;     // raw unquoted text to match (case-insensitive)
        QString replacement; // canonical double-quoted identifier
    };
    QList<IdentRule> rules;
    QSet<QString> seenPatterns;
    QSet<QString> exactSingleWords;

    auto registerIdent = [&](const QString &name) {
        const QString trimmed = name.trimmed();
        if (trimmed.isEmpty())
            return;
        const bool needsQuotes = trimmed.contains(QLatin1Char(' ')) ||
                                 trimmed.contains(QLatin1Char('-')) ||
                                 trimmed.contains(QLatin1Char('/')) ||
                                 trimmed.contains(QLatin1Char('.'));
        if (!needsQuotes) {
            exactSingleWords.insert(trimmed.toLower());
            return;
        }
        const QString quoted = quoteIdent(trimmed);
        const QString lower = trimmed.toLower();
        if (!seenPatterns.contains(lower)) {
            seenPatterns.insert(lower);
            rules.append({trimmed, quoted});
        }
        // Also map snake_case guess (e.g. vinyl_records -> "Vinyl Records").
        QString snake = trimmed;
        snake.replace(QRegularExpression(QStringLiteral("[\\s\\-/]+")), QStringLiteral("_"));
        const QString snakeLower = snake.toLower();
        if (snakeLower != lower && !seenPatterns.contains(snakeLower)) {
            seenPatterns.insert(snakeLower);
            rules.append({snake, quoted});
        }
    };

    for (const TableData &t : preparedTables) {
        registerIdent(t.name);
        for (const ColumnSpec &c : t.columns)
            registerIdent(c.name);
    }

    // Remove any snake_case rule that collides with a real single-word identifier.
    rules.erase(std::remove_if(rules.begin(), rules.end(), [&](const IdentRule &r) {
        return !r.pattern.contains(QLatin1Char(' ')) && exactSingleWords.contains(r.pattern.toLower());
    }), rules.end());

    // Longest patterns first so "Annual Value" matches before any shorter substring.
    std::sort(rules.begin(), rules.end(), [](const IdentRule &a, const IdentRule &b) {
        return a.pattern.size() > b.pattern.size();
    });

    auto isWordChar = [](QChar c) {
        return c.isLetterOrNumber() || c == QLatin1Char('_');
    };

    QString out;
    out.reserve(sql.size() + 32);
    const int n = sql.size();
    int i = 0;
    while (i < n) {
        const QChar c = sql.at(i);

        // Preserve line comments verbatim.
        if (c == QLatin1Char('-') && i + 1 < n && sql.at(i + 1) == QLatin1Char('-')) {
            const int start = i;
            i += 2;
            while (i < n && sql.at(i) != QLatin1Char('\n'))
                ++i;
            out += sql.mid(start, i - start);
            continue;
        }
        // Preserve block comments verbatim.
        if (c == QLatin1Char('/') && i + 1 < n && sql.at(i + 1) == QLatin1Char('*')) {
            const int start = i;
            i += 2;
            while (i + 1 < n && !(sql.at(i) == QLatin1Char('*') && sql.at(i + 1) == QLatin1Char('/')))
                ++i;
            i = qMin(n, i + 2);
            out += sql.mid(start, i - start);
            continue;
        }
        // Preserve single-quoted string literals verbatim.
        if (c == QLatin1Char('\'')) {
            const int start = i;
            ++i;
            while (i < n) {
                if (sql.at(i) == QLatin1Char('\'')) {
                    if (i + 1 < n && sql.at(i + 1) == QLatin1Char('\'')) {
                        i += 2;
                        continue;
                    }
                    ++i;
                    break;
                }
                ++i;
            }
            out += sql.mid(start, i - start);
            continue;
        }
        // Preserve already double-quoted identifiers verbatim (except normalize snake_case inside quotes if exact match missing).
        if (c == QLatin1Char('"')) {
            const int start = i;
            ++i;
            while (i < n) {
                if (sql.at(i) == QLatin1Char('"')) {
                    if (i + 1 < n && sql.at(i + 1) == QLatin1Char('"')) {
                        i += 2;
                        continue;
                    }
                    ++i;
                    break;
                }
                ++i;
            }
            out += sql.mid(start, i - start);
            continue;
        }
        // Convert MySQL-style backtick identifiers (`Vinyl Records`) to double quotes.
        if (c == QLatin1Char('`')) {
            const int start = i + 1;
            ++i;
            while (i < n && sql.at(i) != QLatin1Char('`'))
                ++i;
            const QString inner = sql.mid(start, i - start);
            if (i < n)
                ++i;
            out += quoteIdent(inner);
            continue;
        }

        // Check unquoted multi-word / snake_case identifier matches at word boundaries.
        const bool prevIsWord = (i > 0 && isWordChar(sql.at(i - 1)));
        bool matched = false;
        if (!prevIsWord && isWordChar(c)) {
            for (const IdentRule &rule : std::as_const(rules)) {
                const int len = rule.pattern.size();
                if (i + len <= n &&
                    sql.mid(i, len).compare(rule.pattern, Qt::CaseInsensitive) == 0) {
                    const bool nextIsWord = (i + len < n && isWordChar(sql.at(i + len)));
                    if (!nextIsWord) {
                        out += rule.replacement;
                        i += len;
                        matched = true;
                        break;
                    }
                }
            }
        }
        if (!matched) {
            out += c;
            ++i;
        }
    }

    return out;
}

QString SqlAssistant::extractSqlFromResponse(const QString &rawResponse) {
    QString text = rawResponse;

    // Strip any <think>...</think> reasoning block emitted by thinking models.
    static const QRegularExpression thinkRe(
        QStringLiteral("<think>[\\s\\S]*?</think>"),
        QRegularExpression::CaseInsensitiveOption);
    text.remove(thinkRe);
    text = text.trimmed();

    // Prefer fenced ```sql ... ``` or ``` ... ``` block if present.
    static const QRegularExpression fenceRe(
        QStringLiteral("```(?:sqlite|sql)?\\s*([\\s\\S]*?)```"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch fenceMatch = fenceRe.match(text);
    if (fenceMatch.hasMatch())
        text = fenceMatch.captured(1).trimmed();

    // Strip common leading labels like "SQL:" or "Query:".
    static const QRegularExpression prefixRe(
        QStringLiteral("^(?:sql|query)\\s*:\\s*"),
        QRegularExpression::CaseInsensitiveOption);
    text.remove(prefixRe);
    text = text.trimmed();

    // If prose precedes SELECT / WITH, locate the start of the query.
    static const QRegularExpression startRe(
        QStringLiteral("(?:^|\\n)\\s*((?:WITH|SELECT)\\b[\\s\\S]*)$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch startMatch = startRe.match(text);
    if (startMatch.hasMatch())
        text = startMatch.captured(1).trimmed();

    // Trim a single trailing semicolon (keep embedded semicolons so validator can reject multi-statement SQL).
    if (text.endsWith(QLatin1Char(';'))) {
        QString candidate = text.left(text.size() - 1).trimmed();
        if (!candidate.contains(QLatin1Char(';')))
            text = candidate;
    }

    return text.trimmed();
}

bool SqlAssistant::validateReadOnlySql(const QString &sql, QString *errorOut) {
    const QString trimmed = sql.trimmed();
    if (trimmed.isEmpty()) {
        if (errorOut)
            *errorOut = tr("SQL query is empty.");
        return false;
    }

    QStringList tokens;
    bool hasMultiple = false;
    scanSqlTokens(trimmed, &tokens, &hasMultiple);

    if (hasMultiple) {
        if (errorOut)
            *errorOut = tr("Only a single SELECT statement is allowed.");
        return false;
    }
    if (tokens.isEmpty()) {
        if (errorOut)
            *errorOut = tr("SQL query is empty.");
        return false;
    }
    if (tokens.constFirst() != QLatin1String("SELECT") &&
        tokens.constFirst() != QLatin1String("WITH")) {
        if (errorOut)
            *errorOut = tr("Only read-only SELECT queries are allowed.");
        return false;
    }

    static const QSet<QString> forbidden = {
        QStringLiteral("INSERT"),
        QStringLiteral("UPDATE"),
        QStringLiteral("DELETE"),
        QStringLiteral("DROP"),
        QStringLiteral("ALTER"),
        QStringLiteral("CREATE"),
        QStringLiteral("REPLACE"),
        QStringLiteral("ATTACH"),
        QStringLiteral("DETACH"),
        QStringLiteral("PRAGMA"),
        QStringLiteral("VACUUM"),
        QStringLiteral("REINDEX"),
        QStringLiteral("LOAD_EXTENSION"),
    };
    for (const QString &tok : std::as_const(tokens)) {
        if (forbidden.contains(tok)) {
            if (errorOut)
                *errorOut = tr("Blocked non-read-only SQL keyword: %1").arg(tok);
            return false;
        }
    }
    return true;
}

SqlAssistant::QueryResult SqlAssistant::executeReadOnlySql(const QList<TableData> &tables,
                                                           int currentTableId,
                                                           const QString &currentTableName,
                                                           const QString &sql,
                                                           int maxRows) {
    QueryResult res;
    res.sql = sql.trimmed();

    QString validationErr;
    if (!validateReadOnlySql(res.sql, &validationErr)) {
        res.error = validationErr;
        return res;
    }

    QElapsedTimer timer;
    timer.start();

    // Always deduplicate table/column names with the active table placed first
    // so duplicate user table names (e.g. two "Inventory" tables) never fail CREATE TABLE.
    const QList<TableData> prepared = prepareTables(tables, currentTableId, currentTableName, false);
    res.sql = fixUnquotedIdentifiers(res.sql, prepared);
    const QString connName = QStringLiteral("aikku_ai_mem_%1").arg(++s_memDbCounter);

    QString activeTableSqlName = currentTableName;
    QSet<int> currentTableRecordIndices;
    for (const TableData &t : prepared) {
        const bool isActive = (currentTableId > 0 && t.tableId == currentTableId) ||
                              (currentTableId <= 0 && t.name.compare(currentTableName, Qt::CaseInsensitive) == 0);
        if (isActive) {
            activeTableSqlName = t.name;
            for (const RowData &r : t.rows)
                currentTableRecordIndices.insert(r.recordIndex);
            break;
        }
    }

    {
        QSqlDatabase memDb = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        memDb.setDatabaseName(QStringLiteral(":memory:"));
        if (!memDb.open()) {
            res.error = tr("Could not create in-memory SQLite engine: %1").arg(memDb.lastError().text());
        } else {
            bool setupOk = true;
            // Materialize every Aikku table as a flat, typed SQLite table.
            for (const TableData &t : prepared) {
                QStringList colDefs;
                colDefs << QStringLiteral("record_index INTEGER PRIMARY KEY");
                QStringList colPlaceholders;
                colPlaceholders << QStringLiteral("?");
                for (const ColumnSpec &col : t.columns) {
                    colDefs << QStringLiteral("%1 %2").arg(quoteIdent(col.name), sqlColumnType(col.datatype));
                    colPlaceholders << QStringLiteral("?");
                }

                QSqlQuery cq(memDb);
                const QString createSql = QStringLiteral("CREATE TABLE %1 (%2)")
                                              .arg(quoteIdent(t.name), colDefs.join(QStringLiteral(", ")));
                if (!cq.exec(createSql)) {
                    res.error = tr("Could not prepare table \"%1\": %2").arg(t.name, cq.lastError().text());
                    setupOk = false;
                    break;
                }

                if (!t.rows.isEmpty()) {
                    memDb.transaction();
                    QSqlQuery iq(memDb);
                    iq.prepare(QStringLiteral("INSERT INTO %1 VALUES (%2)")
                                   .arg(quoteIdent(t.name), colPlaceholders.join(QStringLiteral(", "))));
                    for (const RowData &row : t.rows) {
                        iq.addBindValue(row.recordIndex);
                        for (int c = 0; c < t.columns.size(); ++c) {
                            const QString raw = (c < row.values.size()) ? row.values.at(c) : QString();
                            const QString &dt = t.columns.at(c).datatype;
                            if (raw.trimmed().isEmpty()) {
                                iq.addBindValue(QVariant());
                            } else if (dt == QLatin1String("Number") ||
                                       dt == QLatin1String("Euros") ||
                                       dt == QLatin1String("Formula")) {
                                double num = 0.0;
                                if (parseDoubleFlexibleSql(raw, &num))
                                    iq.addBindValue(num);
                                else
                                    iq.addBindValue(QVariant());
                            } else if (dt == QLatin1String("Stars")) {
                                bool okInt = false;
                                const int v = raw.trimmed().toInt(&okInt);
                                iq.addBindValue(okInt ? QVariant(v) : QVariant());
                            } else if (dt == QLatin1String("YesNo")) {
                                const QString low = raw.trimmed().toLower();
                                if (low == QLatin1String("true") || low == QLatin1String("1") || low == QLatin1String("yes"))
                                    iq.addBindValue(1);
                                else if (low == QLatin1String("false") || low == QLatin1String("0") || low == QLatin1String("no"))
                                    iq.addBindValue(0);
                                else
                                    iq.addBindValue(QVariant());
                            } else {
                                iq.addBindValue(raw);
                            }
                        }
                        if (!iq.exec()) {
                            res.error = tr("Could not populate table \"%1\": %2").arg(t.name, iq.lastError().text());
                            setupOk = false;
                            break;
                        }
                    }
                    memDb.commit();
                    if (!setupOk)
                        break;
                }
            }

            if (setupOk) {
                QSqlQuery pragmaQ(memDb);
                pragmaQ.exec(QStringLiteral("PRAGMA query_only = ON"));

                QSqlQuery sq(memDb);
                if (!sq.exec(res.sql)) {
                    res.error = sq.lastError().databaseText().isEmpty()
                                    ? sq.lastError().text()
                                    : sq.lastError().databaseText();
                } else {
                    const QSqlRecord rec = sq.record();
                    int recIdxCol = -1;
                    QList<int> keptCols;
                    keptCols.reserve(rec.count());
                    for (int i = 0; i < rec.count(); ++i) {
                        const QString colName = rec.fieldName(i);
                        if (colName.compare(QStringLiteral("record_index"), Qt::CaseInsensitive) == 0) {
                            if (recIdxCol >= 0)
                                continue; // Hide duplicate record_index if query used SELECT record_index, *
                            recIdxCol = i;
                        }
                        keptCols.append(i);
                        res.columns.append(colName);
                    }

                    // Only treat record_index values as belonging to the current table when the
                    // query references the current table (so querying another table doesn't falsely
                    // filter the active table's rows).
                    const bool referencesCurrentTable =
                        !activeTableSqlName.isEmpty() &&
                        (prepared.size() == 1 ||
                         res.sql.contains(activeTableSqlName, Qt::CaseInsensitive));

                    QSet<int> seenMatched;
                    while (sq.next()) {
                        ++res.totalRows;
                        if (recIdxCol >= 0 && referencesCurrentTable) {
                            bool okInt = false;
                            const int idx = sq.value(recIdxCol).toInt(&okInt);
                            if (okInt && currentTableRecordIndices.contains(idx) && !seenMatched.contains(idx)) {
                                seenMatched.insert(idx);
                                res.matchedRecordIndices.append(idx);
                            }
                        }
                        if (res.rows.size() < maxRows) {
                            QStringList rowVals;
                            rowVals.reserve(keptCols.size());
                            for (int i : keptCols) {
                                const QVariant v = sq.value(i);
                                if (v.isNull())
                                    rowVals.append(QString());
                                else if (v.typeId() == QMetaType::Double)
                                    rowVals.append(QString::number(v.toDouble(), 'f', 2).remove(QRegularExpression(QStringLiteral("\\.?0+$"))));
                                else
                                    rowVals.append(v.toString());
                            }
                            res.rows.append(rowVals);
                        } else {
                            res.truncated = true;
                        }
                    }
                    res.ok = true;
                }
            }
            memDb.close();
        }
    }
    QSqlDatabase::removeDatabase(connName);
    res.elapsedMs = static_cast<double>(timer.nsecsElapsed()) / 1e6;
    return res;
}

void SqlAssistant::setBusyState(bool busy, const QString &status) {
    m_busy = busy;
    m_statusMessage = status;
    emit stateChanged();
}

void SqlAssistant::cleanupActiveRequest() {
    ++m_requestGeneration;
    m_healthTimer.stop();
    if (m_activeReply) {
        m_activeReply->disconnect(this);
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
    if (m_healthReply) {
        m_healthReply->disconnect(this);
        m_healthReply->abort();
        m_healthReply->deleteLater();
        m_healthReply = nullptr;
    }
    if (m_cliProcess) {
        m_cliProcess->disconnect(this);
        if (m_cliProcess->state() != QProcess::NotRunning) {
            m_cliProcess->kill();
            m_cliProcess->waitForFinished(500);
        }
        m_cliProcess->deleteLater();
        m_cliProcess = nullptr;
    }
}

void SqlAssistant::cancel() {
    if (!m_busy)
        return;
    cleanupActiveRequest();
    setBusyState(false, {});
}

void SqlAssistant::stopServer() {
    m_healthTimer.stop();
    m_serverReady = false;
    m_serverPort = 0;
    m_serverModelPath.clear();
    if (m_serverProcess) {
        m_serverProcess->disconnect(this);
        if (m_serverProcess->state() != QProcess::NotRunning) {
            m_serverProcess->terminate();
            if (!m_serverProcess->waitForFinished(1500)) {
                m_serverProcess->kill();
                m_serverProcess->waitForFinished(1000);
            }
        }
        m_serverProcess->deleteLater();
        m_serverProcess = nullptr;
    }
    emit stateChanged();
}

void SqlAssistant::ask(const QString &prompt, const QList<TableData> &tables,
                       int currentTableId, const QString &currentTableName,
                       bool includeAllTables) {
    cleanupActiveRequest();

    const QString cleanedPrompt = prompt.trimmed();
    if (cleanedPrompt.isEmpty()) {
        finishWithError(tr("Enter a question to query your records."));
        return;
    }
    if (tables.isEmpty()) {
        finishWithError(tr("Create a table first before running an AI query."));
        return;
    }

    m_activePrompt = cleanedPrompt;
    m_activeTables = tables;
    m_activeCurrentTableId = currentTableId;
    m_activeCurrentTable = currentTableName;
    m_activeSchemaDdl = buildSchemaPrompt(tables, currentTableId, currentTableName, !includeAllTables);
    m_lastGeneratedSql.clear();
    m_lastSqlError.clear();
    m_repairAttempted = false;

    if (m_mode == QLatin1String("server")) {
        setBusyState(true, tr("Generating SQL…"));
        sendChatRequest(normalizeServerBaseUrl(m_serverUrl) + QStringLiteral("/v1/chat/completions"), false);
        return;
    }

    // Local llama.cpp mode.
    if (m_modelPath.isEmpty())
        refreshAvailableModels();
    if (m_modelPath.isEmpty() || !QFileInfo::exists(m_modelPath)) {
        finishWithError(tr("No GGUF model selected. Choose a local .gguf model file or switch to an external llama-server URL."));
        return;
    }

    if (!resolvedLlamaServerBinary().isEmpty()) {
        ensureManagedServerAndSend();
    } else if (!resolvedLlamaCliBinary().isEmpty()) {
        runLlamaCliFallback();
    } else {
        finishWithError(tr("Could not find llama-server or llama-cli. Install llama-cpp or switch to an external server URL."));
    }
}

void SqlAssistant::ensureManagedServerAndSend() {
    if (m_serverProcess && m_serverProcess->state() == QProcess::Running &&
        m_serverModelPath == m_modelPath && m_serverReady && m_serverPort > 0) {
        setBusyState(true, tr("Generating SQL…"));
        sendChatRequest(QStringLiteral("http://127.0.0.1:%1/v1/chat/completions").arg(m_serverPort), false);
        return;
    }

    if (m_serverProcess && m_serverModelPath != m_modelPath)
        stopServer();

    if (!m_serverProcess || m_serverProcess->state() == QProcess::NotRunning) {
        const QString bin = resolvedLlamaServerBinary();
        if (bin.isEmpty()) {
            finishWithError(tr("Could not find llama-server."));
            return;
        }
        const quint16 port = pickFreeLoopbackPort();
        if (port == 0) {
            finishWithError(tr("Could not allocate a local port for llama-server."));
            return;
        }

        if (m_serverProcess) {
            m_serverProcess->deleteLater();
            m_serverProcess = nullptr;
        }

        m_serverProcess = new QProcess(this);
        m_serverProcess->setProcessChannelMode(QProcess::MergedChannels);
        m_serverPort = port;
        m_serverModelPath = m_modelPath;
        m_serverReady = false;
        m_serverLogTail.clear();

        // Continuously drain llama-server stdout/stderr so the OS pipe buffer
        // can never fill up and stall the server across repeated queries.
        connect(m_serverProcess, &QProcess::readyReadStandardOutput, this, [this]() {
            if (!m_serverProcess)
                return;
            m_serverLogTail += QString::fromUtf8(m_serverProcess->readAllStandardOutput());
            if (m_serverLogTail.size() > 4096)
                m_serverLogTail = m_serverLogTail.right(4096);
        });

        const int threads = qBound(1, QThread::idealThreadCount(), 8);
        const QStringList args = {
            QStringLiteral("-m"), m_modelPath,
            QStringLiteral("--host"), QStringLiteral("127.0.0.1"),
            QStringLiteral("--port"), QString::number(m_serverPort),
            QStringLiteral("-c"), QStringLiteral("4096"),
            QStringLiteral("-t"), QString::number(threads),
            QStringLiteral("--no-webui"),
        };

        connect(m_serverProcess, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus) {
            const bool wasBusy = m_busy;
            if (m_serverProcess)
                m_serverLogTail += QString::fromUtf8(m_serverProcess->readAll());
            const QString output = m_serverLogTail.trimmed().right(240);
            m_serverReady = false;
            m_healthTimer.stop();
            emit stateChanged();
            if (wasBusy) {
                finishWithError(output.isEmpty()
                                    ? tr("llama-server exited unexpectedly (code %1).").arg(exitCode)
                                    : tr("llama-server exited (code %1): %2").arg(exitCode).arg(output));
            }
        });

        connect(m_serverProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
            if (m_busy) {
                const QString err = m_serverProcess ? m_serverProcess->errorString() : QString();
                finishWithError(tr("Could not start llama-server: %1").arg(err));
            }
        });

        setBusyState(true, tr("Starting llama-server…"));
        m_serverProcess->start(bin, args);
    } else {
        setBusyState(true, tr("Waiting for llama-server…"));
    }

    m_healthAttempts = 0;
    pollServerHealth();
}

void SqlAssistant::pollServerHealth() {
    if (!m_busy || !m_serverProcess || m_serverProcess->state() == QProcess::NotRunning)
        return;

    if (m_healthAttempts >= kMaxHealthAttempts) {
        finishWithError(tr("Timed out waiting for llama-server to load the model."));
        return;
    }
    ++m_healthAttempts;

    const int gen = m_requestGeneration;
    QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1/health").arg(m_serverPort)));
    req.setTransferTimeout(2000);
    m_healthReply = m_nam.get(req);
    connect(m_healthReply, &QNetworkReply::finished, this, [this, gen, reply = m_healthReply]() {
        if (!reply)
            return;
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QNetworkReply::NetworkError netErr = reply->error();
        reply->deleteLater();
        if (m_healthReply == reply)
            m_healthReply = nullptr;
        if (gen != m_requestGeneration || !m_busy)
            return;

        if (netErr == QNetworkReply::NoError && httpStatus == 200) {
            m_serverReady = true;
            setBusyState(true, tr("Generating SQL…"));
            sendChatRequest(QStringLiteral("http://127.0.0.1:%1/v1/chat/completions").arg(m_serverPort), false);
        } else {
            m_healthTimer.start(kHealthPollMs);
        }
    });
}

void SqlAssistant::sendChatRequest(const QString &endpointUrl, bool isRepair) {
    const int gen = m_requestGeneration;

    QJsonArray messages;
    messages.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("system")},
        {QStringLiteral("content"), buildSystemPrompt(m_activeSchemaDdl, m_activeCurrentTable)},
    });
    messages.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), m_activePrompt},
    });
    if (isRepair && !m_lastGeneratedSql.isEmpty()) {
        messages.append(QJsonObject{
            {QStringLiteral("role"), QStringLiteral("assistant")},
            {QStringLiteral("content"), m_lastGeneratedSql},
        });
        messages.append(QJsonObject{
            {QStringLiteral("role"), QStringLiteral("user")},
            {QStringLiteral("content"),
             QStringLiteral("SQLite returned an error: %1\nFix the SQLite SELECT query and output ONLY the corrected SQL.").arg(m_lastSqlError)},
        });
    }

    QJsonObject payload;
    payload.insert(QStringLiteral("messages"), messages);
    payload.insert(QStringLiteral("temperature"), 0.0);
    payload.insert(QStringLiteral("max_tokens"), 256);
    payload.insert(QStringLiteral("stream"), false);

    QNetworkRequest req{QUrl(endpointUrl)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(kHttpTimeoutMs);

    m_activeReply = m_nam.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(m_activeReply, &QNetworkReply::finished, this, [this, gen, reply = m_activeReply]() {
        if (!reply)
            return;
        const QByteArray body = reply->readAll();
        const QNetworkReply::NetworkError netErr = reply->error();
        const QString errStr = reply->errorString();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        reply->deleteLater();
        if (m_activeReply == reply)
            m_activeReply = nullptr;

        if (gen != m_requestGeneration || !m_busy)
            return;

        if (netErr != QNetworkReply::NoError) {
            finishWithError(tr("Could not reach llama-server: %1").arg(errStr));
            return;
        }
        if (httpStatus < 200 || httpStatus >= 300) {
            finishWithError(tr("llama-server returned HTTP %1: %2").arg(httpStatus).arg(QString::fromUtf8(body).left(200)));
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(body);
        if (!doc.isObject()) {
            finishWithError(tr("llama-server returned an unexpected response."));
            return;
        }
        const QJsonObject root = doc.object();
        QString content;
        const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
        if (!choices.isEmpty()) {
            const QJsonObject first = choices.first().toObject();
            content = first.value(QStringLiteral("message")).toObject().value(QStringLiteral("content")).toString();
            if (content.isEmpty())
                content = first.value(QStringLiteral("text")).toString();
        }
        if (content.isEmpty())
            content = root.value(QStringLiteral("content")).toString();

        if (content.trimmed().isEmpty()) {
            finishWithError(tr("Model returned an empty response."));
            return;
        }

        handleModelTextResponse(content);
    });
}

void SqlAssistant::runLlamaCliFallback() {
    const QString bin = resolvedLlamaCliBinary();
    if (bin.isEmpty()) {
        finishWithError(tr("Could not find llama-cli."));
        return;
    }

    const int gen = m_requestGeneration;
    m_cliProcess = new QProcess(this);
    const int threads = qBound(1, QThread::idealThreadCount(), 8);
    const QString sysPrompt = buildSystemPrompt(m_activeSchemaDdl, m_activeCurrentTable);
    const QString fullPrompt = QStringLiteral("%1\n\nQuestion: %2\nSQL:\n").arg(sysPrompt, m_activePrompt);

    const QStringList args = {
        QStringLiteral("-m"), m_modelPath,
        QStringLiteral("-t"), QString::number(threads),
        QStringLiteral("-c"), QStringLiteral("4096"),
        QStringLiteral("-n"), QStringLiteral("512"),
        QStringLiteral("--temp"), QStringLiteral("0.0"),
        QStringLiteral("--no-display-prompt"),
        QStringLiteral("-p"), fullPrompt,
    };

    connect(m_cliProcess, &QProcess::finished, this, [this, gen](int exitCode, QProcess::ExitStatus) {
        if (!m_cliProcess)
            return;
        const QString stdoutText = QString::fromUtf8(m_cliProcess->readAllStandardOutput());
        const QString stderrText = QString::fromUtf8(m_cliProcess->readAllStandardError()).trimmed();
        m_cliProcess->deleteLater();
        m_cliProcess = nullptr;
        if (gen != m_requestGeneration || !m_busy)
            return;
        if (exitCode != 0 && stdoutText.trimmed().isEmpty()) {
            finishWithError(tr("llama-cli failed (code %1): %2").arg(exitCode).arg(stderrText.right(240)));
            return;
        }
        handleModelTextResponse(stdoutText);
    });

    connect(m_cliProcess, &QProcess::errorOccurred, this, [this, gen](QProcess::ProcessError) {
        if (gen != m_requestGeneration || !m_busy)
            return;
        const QString err = m_cliProcess ? m_cliProcess->errorString() : QString();
        finishWithError(tr("Could not start llama-cli: %1").arg(err));
    });

    setBusyState(true, tr("Running llama-cli…"));
    m_cliProcess->start(bin, args);
}

void SqlAssistant::handleModelTextResponse(const QString &rawText) {
    const QString sql = extractSqlFromResponse(rawText);
    if (sql.isEmpty()) {
        finishWithError(tr("Model did not return a SQL query."));
        return;
    }

    setBusyState(true, tr("Running SQL…"));
    const QueryResult res = executeReadOnlySql(m_activeTables, m_activeCurrentTableId, m_activeCurrentTable, sql);
    if (res.ok) {
        finishWithSuccess(res);
        return;
    }

    // Attempt one automatic repair turn when running over HTTP (managed or external server).
    const bool canRepair = !m_repairAttempted &&
                           (m_mode == QLatin1String("server") || (m_serverReady && m_serverPort > 0));
    if (canRepair) {
        m_repairAttempted = true;
        m_lastGeneratedSql = sql;
        m_lastSqlError = res.error;
        setBusyState(true, tr("Refining SQL…"));
        const QString endpoint = (m_mode == QLatin1String("server"))
                                     ? normalizeServerBaseUrl(m_serverUrl) + QStringLiteral("/v1/chat/completions")
                                     : QStringLiteral("http://127.0.0.1:%1/v1/chat/completions").arg(m_serverPort);
        sendChatRequest(endpoint, true);
        return;
    }

    finishWithError(res.error, sql);
}

void SqlAssistant::finishWithError(const QString &error, const QString &generatedSql) {
    setBusyState(false, {});
    emit queryFailed(error, generatedSql);
}

void SqlAssistant::finishWithSuccess(const QueryResult &result) {
    setBusyState(false, {});
    emit queryCompleted(result);
}

SqlAssistant::QueryResult SqlAssistant::askBlocking(const QString &prompt,
                                                    const QList<TableData> &tables,
                                                    int currentTableId,
                                                    const QString &currentTableName,
                                                    bool includeAllTables,
                                                    int timeoutMs) {
    QueryResult out;
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);

    QMetaObject::Connection c1 = connect(this, &SqlAssistant::queryCompleted, &loop, [&](const QueryResult &r) {
        out = r;
        loop.quit();
    });
    QMetaObject::Connection c2 = connect(this, &SqlAssistant::queryFailed, &loop, [&](const QString &err, const QString &sql) {
        out.ok = false;
        out.error = err;
        out.sql = sql;
        loop.quit();
    });
    connect(&timer, &QTimer::timeout, &loop, [&]() {
        out.ok = false;
        out.error = tr("AI query timed out.");
        cancel();
        loop.quit();
    });

    timer.start(timeoutMs);
    ask(prompt, tables, currentTableId, currentTableName, includeAllTables);
    if (m_busy)
        loop.exec();

    disconnect(c1);
    disconnect(c2);
    return out;
}
