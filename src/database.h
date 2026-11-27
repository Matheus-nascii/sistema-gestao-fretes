#pragma once

#include <QSqlDatabase>
#include <QString>

class DatabaseManager {
public:
    DatabaseManager();
    ~DatabaseManager();

    bool open(QString *errorMessage = nullptr);
    QSqlDatabase database() const;
    QString databasePath() const;

private:
    bool createSchema(QString *errorMessage);
    bool seedIfEmpty(QString *errorMessage);
    bool seedFromResource(QString *errorMessage);

    QString m_connectionName;
    QString m_databasePath;
    QSqlDatabase m_database;
};
