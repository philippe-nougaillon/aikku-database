#include "cli.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>

#include "backend.h"

namespace {
const char *kBundledSkill = R"SKILL(---
name: aikku-database
description: |
  Manage custom SQLite tables, attributes, and records with Aikku Database (a
  desktop tables manager inspired by Aikku Access). Use when creating,
  inspecting, importing, or exporting custom data tables or CSV collections.
---

# Aikku Database

Aikku Database stores custom collections (tables, typed attributes, and records)
in a single SQLite database (`~/.local/share/aikku-database/aikku-database.sqlite`
by default) and can import/export CSV files without needing a display.

## Commands

- `aikku-database tables [--db <path>] [--password-env <VAR>] [--json]` — List all tables, field counts, and record counts.
- `aikku-database check [--db <path>] [--password-env <VAR>] [--json]` — Validate tables, required fields, and formulas.
- `aikku-database import <file.csv> [--table <name>] [--db <path>] [--password-env <VAR>] [--json]` — Import a CSV file into a new or existing table.
- `aikku-database export <table-name> <output.csv> [--db <path>] [--password-env <VAR>] [--json]` — Export a table to CSV.
- `aikku-database print <table-name> <output.pdf> [--records 1,2,3] [--layout table|cards] [--orientation auto|portrait|landscape] [--paper a4|letter] [--db <path>] [--password-env <VAR>] [--json]` — Render a formatted PDF report of table records.
- `aikku-database sql "<SELECT ...>" [--table <name>] [--db <path>] [--password-env <VAR>] [--json]` — Run a read-only SQLite query against the relational view of the database.
- `aikku-database ask "<question>" [--table <name>] [--model <path.gguf>] [--server <url>] [--db <path>] [--password-env <VAR>] [--json]` — Translate a natural-language question to SQL via local llama.cpp and run it.
- `aikku-database open [database.sqlite|file.csv]` — Open the desktop GUI.
)SKILL";

void printError(const QString &msg, bool json) {
    if (json) {
        QJsonObject obj;
        obj.insert(QStringLiteral("ok"), false);
        obj.insert(QStringLiteral("error"), msg);
        QTextStream(stderr) << QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)) << "\n";
    } else {
        QTextStream(stderr) << "aikku-database: " << msg << "\n";
    }
}
} // namespace

namespace Cli {

bool isHeadlessCommand(int argc, char *argv[]) {
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QLatin1String("--screenshot"))
            return true;
    }
    if (argc < 2)
        return false;
    const QString first = QString::fromLocal8Bit(argv[1]);
    return first == QLatin1String("tables") ||
           first == QLatin1String("check") ||
           first == QLatin1String("import") ||
           first == QLatin1String("export") ||
           first == QLatin1String("print") ||
           first == QLatin1String("sql") ||
           first == QLatin1String("ask") ||
           first == QLatin1String("skill") ||
           first == QLatin1String("help") ||
           first == QLatin1String("--help") ||
           first == QLatin1String("-h") ||
           first == QLatin1String("--version") ||
           first == QLatin1String("-v");
}

int run(const QStringList &args) {
    if (args.size() < 2)
        return 1;

    const QString cmd = args.at(1);
    bool json = args.contains(QStringLiteral("--json"));
    QString dbPath;
    QString passwordEnv;
    for (int i = 2; i < args.size(); ++i) {
        if (args.at(i) == QLatin1String("--db") && i + 1 < args.size()) {
            dbPath = args.at(++i);
        } else if (args.at(i) == QLatin1String("--password-env") && i + 1 < args.size()) {
            passwordEnv = args.at(++i);
        }
    }

    if (cmd == QLatin1String("--version") || cmd == QLatin1String("-v")) {
        QTextStream(stdout) << "aikku-database 1.1.1\n";
        return 0;
    }

    if (cmd == QLatin1String("help") || cmd == QLatin1String("--help") || cmd == QLatin1String("-h")) {
        QTextStream out(stdout);
        out << "Usage: aikku-database [command] [options]\n\n"
            << "Editor:\n"
            << "  open [file.sqlite|file.csv]          Open the desktop application\n\n"
            << "Headless commands:\n"
            << "  tables [--db <path>] [--password-env <VAR>] [--json]        List tables in the database\n"
            << "  check [--db <path>] [--password-env <VAR>] [--json]         Check required fields and formulas\n"
            << "  import <csv> [--db <path>] [--password-env <VAR>] [--json]  Import a CSV file as a table\n"
            << "  export <table> <csv> [--db <path>] [--password-env <VAR>]   Export a table to CSV\n"
            << "  print <table> <pdf> [--records 1,2] [--layout table|cards]  Render a formatted PDF report\n"
            << "  sql \"<SELECT ...>\" [--table <name>] [--db <path>] [--json]  Run a read-only SQL query\n"
            << "  ask \"<question>\" [--table <name>] [--model <gguf>] [--json] Query records via local llama.cpp\n"
            << "  skill [install]                                             Print or install the agent skill\n";
        return 0;
    }

    if (cmd == QLatin1String("skill")) {
        if (args.size() >= 3 && args.at(2) == QLatin1String("install")) {
            const QString targetDir = QDir::homePath() + QStringLiteral("/.config/omarchy/skills/aikku-database");
            QDir().mkpath(targetDir);
            const QString targetFile = targetDir + QStringLiteral("/SKILL.md");
            QSaveFile sf(targetFile);
            sf.setDirectWriteFallback(false);
            if (!sf.open(QIODevice::WriteOnly | QIODevice::Text) ||
                sf.write(kBundledSkill) < 0 || !sf.commit()) {
                printError(QStringLiteral("Could not write skill to %1").arg(targetFile), json);
                return 1;
            }
            if (json) {
                QJsonObject obj{{QStringLiteral("ok"), true}, {QStringLiteral("path"), targetFile}};
                QTextStream(stdout) << QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)) << "\n";
            } else {
                QTextStream(stdout) << "Installed skill to " << targetFile << "\n";
            }
            return 0;
        }
        QTextStream(stdout) << kBundledSkill;
        return 0;
    }

    Backend backend(dbPath);
    if (!backend.errorMessage().isEmpty()) {
        printError(backend.errorMessage(), json);
        return 1;
    }
    if (backend.isLocked()) {
        if (passwordEnv.isEmpty()) {
            printError(QStringLiteral("Database is password-protected. Pass --password-env <VAR> or unlock it in the app."), json);
            return 1;
        }
        const QString pass = qEnvironmentVariable(passwordEnv.toUtf8().constData());
        if (!backend.unlock(pass)) {
            printError(backend.errorMessage().isEmpty()
                           ? QStringLiteral("Could not unlock encrypted database.")
                           : backend.errorMessage(),
                       json);
            return 1;
        }
    }

    if (cmd == QLatin1String("tables")) {
        const QVariantList tableList = backend.tables();
        if (json) {
            QJsonArray arr;
            for (const QVariant &v : tableList)
                arr.append(QJsonObject::fromVariantMap(v.toMap()));
            QJsonObject root{{QStringLiteral("ok"), true},
                             {QStringLiteral("database"), backend.databasePath()},
                             {QStringLiteral("tables"), arr}};
            QTextStream(stdout) << QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)) << "\n";
        } else {
            QTextStream out(stdout);
            for (const QVariant &v : tableList) {
                const QVariantMap m = v.toMap();
                out << m.value(QStringLiteral("name")).toString()
                    << " (" << m.value(QStringLiteral("recordCount")).toInt() << " records, "
                    << m.value(QStringLiteral("fieldCount")).toInt() << " attributes)\n";
            }
        }
        return 0;
    }

    if (cmd == QLatin1String("check")) {
        QJsonArray issues;
        const QVariantList tableList = backend.tables();
        for (const QVariant &tv : tableList) {
            const QVariantMap tmap = tv.toMap();
            const int tId = tmap.value(QStringLiteral("id")).toInt();
            const QString tName = tmap.value(QStringLiteral("name")).toString();
            backend.selectTable(tId);
            const QVariantList fList = backend.fields();
            const QVariantList rList = backend.records();
            for (const QVariant &rv : rList) {
                const QVariantMap rmap = rv.toMap();
                const int recIdx = rmap.value(QStringLiteral("recordIndex")).toInt();
                const QVariantList cells = rmap.value(QStringLiteral("cells")).toList();
                for (int i = 0; i < cells.size() && i < fList.size(); ++i) {
                    const QVariantMap fmap = fList.at(i).toMap();
                    const QVariantMap cmap = cells.at(i).toMap();
                    const QString raw = cmap.value(QStringLiteral("rawValue")).toString();
                    if (fmap.value(QStringLiteral("obligatoire")).toBool() && raw.trimmed().isEmpty()) {
                        issues.append(QJsonObject{
                            {QStringLiteral("table"), tName},
                            {QStringLiteral("recordIndex"), recIdx},
                            {QStringLiteral("field"), fmap.value(QStringLiteral("name")).toString()},
                            {QStringLiteral("problem"), QStringLiteral("Missing required value")},
                        });
                    }
                    if (fmap.value(QStringLiteral("datatype")).toString() == QLatin1String("Formula") &&
                        raw == QLatin1String("err")) {
                        issues.append(QJsonObject{
                            {QStringLiteral("table"), tName},
                            {QStringLiteral("recordIndex"), recIdx},
                            {QStringLiteral("field"), fmap.value(QStringLiteral("name")).toString()},
                            {QStringLiteral("problem"), QStringLiteral("Invalid formula evaluation")},
                        });
                    }
                }
            }
        }
        const bool ok = issues.isEmpty();
        if (json) {
            QJsonObject root{{QStringLiteral("ok"), ok},
                             {QStringLiteral("issues"), issues}};
            QTextStream(stdout) << QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)) << "\n";
        } else if (!ok) {
            for (const QJsonValue &val : issues) {
                const QJsonObject o = val.toObject();
                QTextStream(stderr) << o.value(QStringLiteral("table")).toString()
                                    << " #" << o.value(QStringLiteral("recordIndex")).toInt()
                                    << " [" << o.value(QStringLiteral("field")).toString() << "]: "
                                    << o.value(QStringLiteral("problem")).toString() << "\n";
            }
        } else {
            QTextStream(stdout) << "OK (" << tableList.size() << " tables checked)\n";
        }
        return ok ? 0 : 1;
    }

    if (cmd == QLatin1String("import")) {
        QString csvPath;
        for (int i = 2; i < args.size(); ++i) {
            const QString a = args.at(i);
            if (a == QLatin1String("--db")) {
                ++i;
                continue;
            }
            if (a.startsWith(QLatin1String("--")))
                continue;
            csvPath = a;
            break;
        }
        if (csvPath.isEmpty()) {
            printError(QStringLiteral("Usage: aikku import <file.csv> [--db <path>] [--json]"), json);
            return 1;
        }
        if (!backend.importCsvFile(csvPath, 0)) {
            printError(backend.errorMessage(), json);
            return 1;
        }
        if (json) {
            QJsonObject root{{QStringLiteral("ok"), true},
                             {QStringLiteral("table"), backend.currentTableName()},
                             {QStringLiteral("records"), backend.recordCount()}};
            QTextStream(stdout) << QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)) << "\n";
        } else {
            QTextStream(stdout) << backend.noticeMessage() << "\n";
        }
        return 0;
    }

    if (cmd == QLatin1String("export")) {
        QStringList positional;
        for (int i = 2; i < args.size(); ++i) {
            const QString a = args.at(i);
            if (a == QLatin1String("--db")) {
                ++i;
                continue;
            }
            if (a.startsWith(QLatin1String("--")))
                continue;
            positional.append(a);
        }
        if (positional.size() < 2) {
            printError(QStringLiteral("Usage: aikku export <table-name> <output.csv> [--db <path>] [--json]"), json);
            return 1;
        }
        const QString tableName = positional.at(0);
        const QString outPath = positional.at(1);
        int foundId = 0;
        for (const QVariant &tv : backend.tables()) {
            const QVariantMap m = tv.toMap();
            if (m.value(QStringLiteral("name")).toString().compare(tableName, Qt::CaseInsensitive) == 0) {
                foundId = m.value(QStringLiteral("id")).toInt();
                break;
            }
        }
        if (foundId <= 0) {
            printError(QStringLiteral("Table \"%1\" not found.").arg(tableName), json);
            return 1;
        }
        backend.selectTable(foundId);
        if (!backend.exportCsvFile(outPath)) {
            printError(backend.errorMessage(), json);
            return 1;
        }
        if (json) {
            QJsonObject root{{QStringLiteral("ok"), true},
                             {QStringLiteral("table"), backend.currentTableName()},
                             {QStringLiteral("output"), QFileInfo(outPath).absoluteFilePath()},
                             {QStringLiteral("records"), backend.recordCount()}};
            QTextStream(stdout) << QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)) << "\n";
        } else {
            QTextStream(stdout) << backend.noticeMessage() << "\n";
        }
        return 0;
    }

    if (cmd == QLatin1String("print")) {
        QStringList positional;
        QString layoutMode = QStringLiteral("table");
        QString orientation = QStringLiteral("auto");
        QString paperSize = backend.defaultPaperSize();
        QString recordsArg;
        bool includeImages = true;
        bool includeFooter = true;
        bool includeRecordNumbers = true;

        for (int i = 2; i < args.size(); ++i) {
            const QString a = args.at(i);
            if ((a == QLatin1String("--db") || a == QLatin1String("--password-env")) && i + 1 < args.size()) {
                ++i;
            } else if (a == QLatin1String("--layout") && i + 1 < args.size()) {
                layoutMode = args.at(++i);
            } else if (a == QLatin1String("--orientation") && i + 1 < args.size()) {
                orientation = args.at(++i);
            } else if (a == QLatin1String("--paper") && i + 1 < args.size()) {
                paperSize = args.at(++i);
            } else if (a == QLatin1String("--records") && i + 1 < args.size()) {
                recordsArg = args.at(++i);
            } else if (a == QLatin1String("--no-images")) {
                includeImages = false;
            } else if (a == QLatin1String("--no-footer")) {
                includeFooter = false;
            } else if (a == QLatin1String("--no-numbers")) {
                includeRecordNumbers = false;
            } else if (!a.startsWith(QLatin1String("--"))) {
                positional.append(a);
            }
        }
        if (positional.size() < 2) {
            printError(QStringLiteral("Usage: aikku-database print <table-name> <output.pdf> [--records 1,2] [--layout table|cards] [--orientation auto|portrait|landscape] [--paper a4|letter] [--db <path>] [--json]"), json);
            return 1;
        }
        const QString tableName = positional.at(0);
        const QString outPath = positional.at(1);
        int foundId = 0;
        for (const QVariant &tv : backend.tables()) {
            const QVariantMap m = tv.toMap();
            if (m.value(QStringLiteral("name")).toString().compare(tableName, Qt::CaseInsensitive) == 0) {
                foundId = m.value(QStringLiteral("id")).toInt();
                break;
            }
        }
        if (foundId <= 0) {
            printError(QStringLiteral("Table \"%1\" not found.").arg(tableName), json);
            return 1;
        }
        backend.selectTable(foundId);

        QString scope = QStringLiteral("filtered");
        if (!recordsArg.trimmed().isEmpty()) {
            scope = QStringLiteral("selected");
            for (const QString &part : recordsArg.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                bool ok = false;
                const int recIdx = part.trimmed().toInt(&ok);
                if (ok && recIdx > 0)
                    backend.setRecordChecked(recIdx, true);
            }
        }

        if (!backend.exportPrintPdf(outPath, scope, layoutMode, orientation, paperSize,
                                    includeImages, includeFooter, includeRecordNumbers,
                                    QColor(QStringLiteral("#2563eb")))) {
            printError(backend.errorMessage(), json);
            return 1;
        }
        if (json) {
            QJsonObject root{{QStringLiteral("ok"), true},
                             {QStringLiteral("table"), backend.currentTableName()},
                             {QStringLiteral("output"), QFileInfo(outPath).absoluteFilePath()},
                             {QStringLiteral("records"), scope == QLatin1String("selected")
                                                             ? backend.checkedRecordCount()
                                                             : backend.recordCount()}};
            QTextStream(stdout) << QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)) << "\n";
        } else {
            QTextStream(stdout) << backend.noticeMessage() << "\n";
        }
        return 0;
    }

    if (cmd == QLatin1String("sql") || cmd == QLatin1String("ask")) {
        QString tableName;
        QString modelPath;
        QString serverUrl;
        bool allTables = false;
        QStringList positional;
        for (int i = 2; i < args.size(); ++i) {
            const QString a = args.at(i);
            if ((a == QLatin1String("--db") || a == QLatin1String("--password-env")) && i + 1 < args.size()) {
                ++i;
            } else if (a == QLatin1String("--table") && i + 1 < args.size()) {
                tableName = args.at(++i);
            } else if (a == QLatin1String("--model") && i + 1 < args.size()) {
                modelPath = args.at(++i);
            } else if (a == QLatin1String("--server") && i + 1 < args.size()) {
                serverUrl = args.at(++i);
            } else if (a == QLatin1String("--all-tables")) {
                allTables = true;
            } else if (!a.startsWith(QLatin1String("--"))) {
                positional.append(a);
            }
        }
        if (positional.isEmpty()) {
            printError(cmd == QLatin1String("sql")
                           ? QStringLiteral("Usage: aikku-database sql \"<SELECT ...>\" [--table <name>] [--db <path>] [--json]")
                           : QStringLiteral("Usage: aikku-database ask \"<question>\" [--table <name>] [--model <path.gguf>] [--server <url>] [--db <path>] [--json]"),
                       json);
            return 1;
        }
        if (!tableName.isEmpty()) {
            int foundId = 0;
            for (const QVariant &tv : backend.tables()) {
                const QVariantMap m = tv.toMap();
                if (m.value(QStringLiteral("name")).toString().compare(tableName, Qt::CaseInsensitive) == 0) {
                    foundId = m.value(QStringLiteral("id")).toInt();
                    break;
                }
            }
            if (foundId <= 0) {
                printError(QStringLiteral("Table \"%1\" not found.").arg(tableName), json);
                return 1;
            }
            backend.selectTable(foundId);
        }

        SqlAssistant::QueryResult res;
        if (cmd == QLatin1String("sql")) {
            res = backend.runSqlBlocking(positional.join(QLatin1Char(' ')));
        } else {
            if (!serverUrl.isEmpty()) {
                backend.setAiMode(QStringLiteral("server"));
                backend.setAiServerUrl(serverUrl);
            } else if (!modelPath.isEmpty()) {
                backend.setAiMode(QStringLiteral("local"));
                backend.setAiModelPath(modelPath);
            }
            res = backend.askAiBlocking(positional.join(QLatin1Char(' ')), allTables);
        }

        if (!res.ok) {
            if (json) {
                QJsonObject obj;
                obj.insert(QStringLiteral("ok"), false);
                obj.insert(QStringLiteral("error"), res.error);
                if (!res.sql.isEmpty())
                    obj.insert(QStringLiteral("sql"), res.sql);
                QTextStream(stderr) << QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)) << "\n";
            } else {
                if (!res.sql.isEmpty())
                    QTextStream(stderr) << "SQL: " << res.sql << "\n";
                printError(res.error, false);
            }
            return 1;
        }

        if (json) {
            QJsonArray colsArr;
            for (const QString &c : res.columns)
                colsArr.append(c);
            QJsonArray rowsArr;
            for (const QStringList &r : res.rows) {
                QJsonArray rowJson;
                for (const QString &cell : r)
                    rowJson.append(cell);
                rowsArr.append(rowJson);
            }
            QJsonArray matchedArr;
            for (int idx : res.matchedRecordIndices)
                matchedArr.append(idx);
            QJsonObject root{
                {QStringLiteral("ok"), true},
                {QStringLiteral("sql"), res.sql},
                {QStringLiteral("columns"), colsArr},
                {QStringLiteral("rows"), rowsArr},
                {QStringLiteral("totalRows"), res.totalRows},
                {QStringLiteral("truncated"), res.truncated},
                {QStringLiteral("matchedRecordIndices"), matchedArr},
            };
            QTextStream(stdout) << QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)) << "\n";
        } else {
            QTextStream out(stdout);
            out << "SQL: " << res.sql << "\n";
            out << res.columns.join(QStringLiteral("\t")) << "\n";
            for (const QStringList &r : res.rows)
                out << r.join(QStringLiteral("\t")) << "\n";
            out << "(" << res.totalRows << " rows)\n";
        }
        return 0;
    }

    printError(QStringLiteral("Unknown command: %1").arg(cmd), json);
    return 1;
}

} // namespace Cli
