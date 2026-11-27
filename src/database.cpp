#include "database.h"

#include <QDir>
#include <QFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>
#include <QUuid>
#include <QVariant>

namespace {

QStringList parseCsvLine(const QString &line)
{
    QStringList cells;
    QString current;
    bool quoted = false;

    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar character = line.at(i);
        if (character == QLatin1Char('"')) {
            if (quoted && i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                current.append(QLatin1Char('"'));
                ++i;
            } else {
                quoted = !quoted;
            }
        } else if (character == QLatin1Char(',') && !quoted) {
            cells.append(current);
            current.clear();
        } else {
            current.append(character);
        }
    }

    cells.append(current);
    return cells;
}

void setError(QString *target, const QString &message)
{
    if (target) {
        *target = message;
    }
}

QString nonNullText(const QString &value)
{
    return value.isNull() ? QStringLiteral("") : value;
}

} // namespace

DatabaseManager::DatabaseManager()
    : m_connectionName(QStringLiteral("biegai-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
{
}

DatabaseManager::~DatabaseManager()
{
    if (m_database.isValid()) {
        m_database.close();
    }
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool DatabaseManager::open(QString *errorMessage)
{
    const QString applicationData = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (applicationData.isEmpty()) {
        setError(errorMessage, QStringLiteral("Não foi possível localizar a pasta de dados do aplicativo."));
        return false;
    }

    QDir directory(applicationData);
    if (!directory.mkpath(QStringLiteral("."))) {
        setError(errorMessage, QStringLiteral("Não foi possível criar a pasta de dados: %1").arg(applicationData));
        return false;
    }

    m_databasePath = directory.filePath(QStringLiteral("biegai_osnildo.sqlite"));
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(m_databasePath);

    if (!m_database.open()) {
        setError(errorMessage, QStringLiteral("Não foi possível abrir o banco SQLite: %1")
                                  .arg(m_database.lastError().text()));
        return false;
    }

    QSqlQuery pragma(m_database);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    pragma.finish();

    return createSchema(errorMessage) && seedIfEmpty(errorMessage);
}

QSqlDatabase DatabaseManager::database() const
{
    return m_database;
}

QString DatabaseManager::databasePath() const
{
    return m_databasePath;
}

bool DatabaseManager::createSchema(QString *errorMessage)
{
    QSqlQuery query(m_database);
    const QString sql = QStringLiteral(R"SQL(
        CREATE TABLE IF NOT EXISTS freights (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            source_row INTEGER NOT NULL DEFAULT 0,
            loading_date TEXT NOT NULL,
            cte TEXT NOT NULL DEFAULT '',
            invoice TEXT NOT NULL DEFAULT '',
            delivery_date TEXT,
            status TEXT NOT NULL CHECK(status IN ('EM_TRANSITO', 'ENTREGUE')),
            weight_kg REAL NOT NULL DEFAULT 0,
            origin TEXT NOT NULL,
            destination TEXT NOT NULL,
            plate TEXT NOT NULL DEFAULT '',
            driver TEXT NOT NULL,
            revenue_mode TEXT NOT NULL CHECK(revenue_mode IN ('POR_TONELADA', 'VALOR_FECHADO')),
            revenue_input REAL NOT NULL DEFAULT 0,
            driver_mode TEXT NOT NULL CHECK(driver_mode IN ('POR_TONELADA', 'VALOR_FECHADO')),
            driver_input REAL NOT NULL DEFAULT 0,
            notes TEXT NOT NULL DEFAULT '',
            created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
            updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
        )
    )SQL");

    if (!query.exec(sql)) {
        setError(errorMessage, QStringLiteral("Falha ao criar a tabela de fretes: %1")
                                  .arg(query.lastError().text()));
        return false;
    }

    if (!query.exec(QStringLiteral(R"SQL(
        CREATE TABLE IF NOT EXISTS app_metadata (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL
        )
    )SQL"))) {
        setError(errorMessage, QStringLiteral("Falha ao criar os metadados do aplicativo: %1")
                                  .arg(query.lastError().text()));
        return false;
    }

    query.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_freights_loading_date ON freights(loading_date)"));
    query.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_freights_status ON freights(status)"));
    query.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_freights_driver ON freights(driver)"));
    return true;
}

bool DatabaseManager::seedIfEmpty(QString *errorMessage)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT value FROM app_metadata WHERE key = 'initial_seed_done'"));
    if (!query.exec()) {
        setError(errorMessage, QStringLiteral("Falha ao verificar o estado da importação: %1")
                                  .arg(query.lastError().text()));
        return false;
    }
    if (query.next()) {
        return true;
    }
    query.finish();

    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM freights")) || !query.next()) {
        setError(errorMessage, QStringLiteral("Falha ao verificar os dados existentes: %1")
                                  .arg(query.lastError().text()));
        return false;
    }

    const qint64 existingRows = query.value(0).toLongLong();
    query.finish();

    if (existingRows > 0) {
        QSqlQuery markImported(m_database);
        if (!markImported.exec(QStringLiteral(
                "INSERT OR REPLACE INTO app_metadata(key, value) VALUES ('initial_seed_done', '1')"))) {
            setError(errorMessage, QStringLiteral("Falha ao registrar o estado da importação: %1")
                                      .arg(markImported.lastError().text()));
            return false;
        }
        markImported.finish();
        return true;
    }

    return seedFromResource(errorMessage);
}

bool DatabaseManager::seedFromResource(QString *errorMessage)
{
    QFile file(QStringLiteral(":/data/biegai_osnildo.csv"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setError(errorMessage, QStringLiteral("O arquivo de dados iniciais não foi encontrado."));
        return false;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    if (!stream.atEnd()) {
        stream.readLine();
    }

    if (!m_database.transaction()) {
        setError(errorMessage, QStringLiteral("Não foi possível iniciar a importação inicial."));
        return false;
    }

    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral(R"SQL(
        INSERT INTO freights (
            source_row, loading_date, cte, invoice, delivery_date, status,
            weight_kg, origin, destination, plate, driver,
            revenue_mode, revenue_input, driver_mode, driver_input, notes
        ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
    )SQL"));

    int imported = 0;
    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        if (line.trimmed().isEmpty()) {
            continue;
        }

        const QStringList cells = parseCsvLine(line);
        if (cells.size() != 16) {
            m_database.rollback();
            setError(errorMessage, QStringLiteral("Linha inválida no arquivo inicial: %1 campos encontrados.")
                                      .arg(cells.size()));
            return false;
        }

        insert.bindValue(0, cells.at(0).toInt());
        insert.bindValue(1, nonNullText(cells.at(1)));
        insert.bindValue(2, nonNullText(cells.at(2)));
        insert.bindValue(3, nonNullText(cells.at(3)));
        insert.bindValue(4, cells.at(4).isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(cells.at(4)));
        insert.bindValue(5, nonNullText(cells.at(5)));
        insert.bindValue(6, cells.at(6).toDouble());
        insert.bindValue(7, nonNullText(cells.at(7)));
        insert.bindValue(8, nonNullText(cells.at(8)));
        insert.bindValue(9, nonNullText(cells.at(9)));
        insert.bindValue(10, nonNullText(cells.at(10)));
        insert.bindValue(11, nonNullText(cells.at(11)));
        insert.bindValue(12, cells.at(12).toDouble());
        insert.bindValue(13, nonNullText(cells.at(13)));
        insert.bindValue(14, cells.at(14).toDouble());
        insert.bindValue(15, nonNullText(cells.at(15)));

        if (!insert.exec()) {
            m_database.rollback();
            setError(errorMessage, QStringLiteral("Falha ao importar os dados iniciais: %1")
                                      .arg(insert.lastError().text()));
            return false;
        }
        ++imported;
    }

    insert.finish();
    file.close();

    if (imported == 0) {
        m_database.rollback();
        setError(errorMessage, QStringLiteral("O arquivo de dados iniciais não possui registros válidos."));
        return false;
    }

    QSqlQuery markImported(m_database);
    if (!markImported.exec(QStringLiteral(
            "INSERT OR REPLACE INTO app_metadata(key, value) VALUES ('initial_seed_done', '1')"))) {
        const QString details = markImported.lastError().text();
        m_database.rollback();
        setError(errorMessage, QStringLiteral("Falha ao finalizar os dados iniciais: %1").arg(details));
        return false;
    }
    markImported.finish();

    if (!m_database.commit()) {
        const QString details = m_database.lastError().text();
        m_database.rollback();
        setError(errorMessage, QStringLiteral("Falha ao confirmar a importação inicial: %1").arg(details));
        return false;
    }

    return true;
}
