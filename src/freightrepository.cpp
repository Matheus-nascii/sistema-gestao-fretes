#include "freightrepository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

void setError(QString *target, const QString &message)
{
    if (target) {
        *target = message;
    }
}

QString nullableDate(const QDate &date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

QString databaseText(const QString &value)
{
    const QString trimmed = value.trimmed();
    return trimmed.isNull() ? QStringLiteral("") : trimmed;
}

} // namespace

FreightRepository::FreightRepository(const QSqlDatabase &database)
    : m_database(database)
{
}

QVector<Freight> FreightRepository::findAll(const FreightFilter &filter, QString *errorMessage) const
{
    QString sql = QStringLiteral(R"SQL(
        SELECT id, source_row, loading_date, cte, invoice, delivery_date, status,
               weight_kg, origin, destination, plate, driver,
               revenue_mode, revenue_input, driver_mode, driver_input, notes
          FROM freights
         WHERE 1 = 1
    )SQL");

    if (!filter.search.trimmed().isEmpty()) {
        sql += QStringLiteral(R"SQL(
            AND (cte LIKE :search OR invoice LIKE :search OR origin LIKE :search
                 OR destination LIKE :search OR plate LIKE :search OR driver LIKE :search)
        )SQL");
    }
    if (!filter.status.isEmpty()) {
        sql += QStringLiteral(" AND status = :status");
    }
    if (filter.periodEnabled && filter.dateFrom.isValid() && filter.dateTo.isValid()) {
        sql += QStringLiteral(" AND loading_date BETWEEN :date_from AND :date_to");
    }
    sql += QStringLiteral(" ORDER BY loading_date DESC, id DESC");

    QSqlQuery query(m_database);
    query.prepare(sql);
    if (!filter.search.trimmed().isEmpty()) {
        query.bindValue(QStringLiteral(":search"), QStringLiteral("%") + filter.search.trimmed() + QStringLiteral("%"));
    }
    if (!filter.status.isEmpty()) {
        query.bindValue(QStringLiteral(":status"), filter.status);
    }
    if (filter.periodEnabled && filter.dateFrom.isValid() && filter.dateTo.isValid()) {
        query.bindValue(QStringLiteral(":date_from"), filter.dateFrom.toString(Qt::ISODate));
        query.bindValue(QStringLiteral(":date_to"), filter.dateTo.toString(Qt::ISODate));
    }

    if (!query.exec()) {
        setError(errorMessage, query.lastError().text());
        return {};
    }

    QVector<Freight> results;
    while (query.next()) {
        results.append(fromQuery(query));
    }
    return results;
}

bool FreightRepository::insert(Freight *freight, QString *errorMessage) const
{
    if (!freight) {
        setError(errorMessage, QStringLiteral("Registro de frete inválido."));
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(R"SQL(
        INSERT INTO freights (
            source_row, loading_date, cte, invoice, delivery_date, status,
            weight_kg, origin, destination, plate, driver,
            revenue_mode, revenue_input, driver_mode, driver_input, notes
        ) VALUES (
            :source_row, :loading_date, :cte, :invoice, :delivery_date, :status,
            :weight_kg, :origin, :destination, :plate, :driver,
            :revenue_mode, :revenue_input, :driver_mode, :driver_input, :notes
        )
    )SQL"));
    bindFreight(query, *freight, false);

    if (!query.exec()) {
        setError(errorMessage, query.lastError().text());
        return false;
    }

    freight->id = query.lastInsertId().toLongLong();
    return true;
}

bool FreightRepository::update(const Freight &freight, QString *errorMessage) const
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(R"SQL(
        UPDATE freights
           SET source_row = :source_row,
               loading_date = :loading_date,
               cte = :cte,
               invoice = :invoice,
               delivery_date = :delivery_date,
               status = :status,
               weight_kg = :weight_kg,
               origin = :origin,
               destination = :destination,
               plate = :plate,
               driver = :driver,
               revenue_mode = :revenue_mode,
               revenue_input = :revenue_input,
               driver_mode = :driver_mode,
               driver_input = :driver_input,
               notes = :notes,
               updated_at = CURRENT_TIMESTAMP
         WHERE id = :id
    )SQL"));
    bindFreight(query, freight, true);

    if (!query.exec()) {
        setError(errorMessage, query.lastError().text());
        return false;
    }
    return true;
}

bool FreightRepository::remove(qint64 id, QString *errorMessage) const
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM freights WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        setError(errorMessage, query.lastError().text());
        return false;
    }
    return query.numRowsAffected() == 1;
}

bool FreightRepository::setDeliveryStatus(const QVector<qint64> &ids, const QDate &deliveryDate,
                                          QString *errorMessage) const
{
    if (ids.isEmpty()) {
        return true;
    }

    // Cópia do identificador da conexão (é a mesma conexão aberta).
    QSqlDatabase database = m_database;
    if (!database.transaction()) {
        setError(errorMessage, QStringLiteral("Não foi possível iniciar a gravação: %1")
                                  .arg(database.lastError().text()));
        return false;
    }

    const bool delivered = deliveryDate.isValid();
    QSqlQuery query(database);
    query.prepare(QStringLiteral(R"SQL(
        UPDATE freights
           SET status = :status,
               delivery_date = :delivery_date,
               updated_at = CURRENT_TIMESTAMP
         WHERE id = :id
    )SQL"));

    for (const qint64 id : ids) {
        query.bindValue(QStringLiteral(":status"),
                        delivered ? QStringLiteral("ENTREGUE") : QStringLiteral("EM_TRANSITO"));
        if (delivered) {
            query.bindValue(QStringLiteral(":delivery_date"), nullableDate(deliveryDate));
        } else {
            query.bindValue(QStringLiteral(":delivery_date"), QVariant(QMetaType::fromType<QString>()));
        }
        query.bindValue(QStringLiteral(":id"), id);

        if (!query.exec()) {
            const QString details = query.lastError().text();
            query.finish();
            database.rollback();
            setError(errorMessage, details);
            return false;
        }
    }
    query.finish();

    if (!database.commit()) {
        const QString details = database.lastError().text();
        database.rollback();
        setError(errorMessage, QStringLiteral("Não foi possível confirmar a gravação: %1").arg(details));
        return false;
    }
    return true;
}

QStringList FreightRepository::distinctOrigins() const
{
    return distinctValues(QStringLiteral("origin"));
}

QStringList FreightRepository::distinctDestinations() const
{
    return distinctValues(QStringLiteral("destination"));
}

Freight FreightRepository::fromQuery(const QSqlQuery &query) const
{
    Freight freight;
    freight.id = query.value(0).toLongLong();
    freight.sourceRow = query.value(1).toInt();
    freight.loadingDate = QDate::fromString(query.value(2).toString(), Qt::ISODate);
    freight.cte = query.value(3).toString();
    freight.invoice = query.value(4).toString();
    freight.deliveryDate = QDate::fromString(query.value(5).toString(), Qt::ISODate);
    freight.status = query.value(6).toString();
    freight.weightKg = query.value(7).toDouble();
    freight.origin = query.value(8).toString();
    freight.destination = query.value(9).toString();
    freight.plate = query.value(10).toString();
    freight.driver = query.value(11).toString();
    freight.revenueMode = query.value(12).toString();
    freight.revenueInput = query.value(13).toDouble();
    freight.driverMode = query.value(14).toString();
    freight.driverInput = query.value(15).toDouble();
    freight.notes = query.value(16).toString();
    return freight;
}

void FreightRepository::bindFreight(QSqlQuery &query, const Freight &freight, bool includeId) const
{
    query.bindValue(QStringLiteral(":source_row"), freight.sourceRow);
    query.bindValue(QStringLiteral(":loading_date"), freight.loadingDate.toString(Qt::ISODate));
    query.bindValue(QStringLiteral(":cte"), databaseText(freight.cte));
    query.bindValue(QStringLiteral(":invoice"), databaseText(freight.invoice));
    if (freight.deliveryDate.isValid()) {
        query.bindValue(QStringLiteral(":delivery_date"), nullableDate(freight.deliveryDate));
    } else {
        query.bindValue(QStringLiteral(":delivery_date"), QVariant(QMetaType::fromType<QString>()));
    }
    query.bindValue(QStringLiteral(":status"), freight.status);
    query.bindValue(QStringLiteral(":weight_kg"), freight.weightKg);
    query.bindValue(QStringLiteral(":origin"), databaseText(freight.origin));
    query.bindValue(QStringLiteral(":destination"), databaseText(freight.destination));
    query.bindValue(QStringLiteral(":plate"), databaseText(freight.plate).toUpper());
    query.bindValue(QStringLiteral(":driver"), databaseText(freight.driver));
    query.bindValue(QStringLiteral(":revenue_mode"), freight.revenueMode);
    query.bindValue(QStringLiteral(":revenue_input"), freight.revenueInput);
    query.bindValue(QStringLiteral(":driver_mode"), freight.driverMode);
    query.bindValue(QStringLiteral(":driver_input"), freight.driverInput);
    query.bindValue(QStringLiteral(":notes"), databaseText(freight.notes));
    if (includeId) {
        query.bindValue(QStringLiteral(":id"), freight.id);
    }
}

QStringList FreightRepository::distinctValues(const QString &column) const
{
    if (column != QStringLiteral("origin") && column != QStringLiteral("destination")) {
        return {};
    }

    QStringList values;
    QSqlQuery query(m_database);
    if (query.exec(QStringLiteral("SELECT DISTINCT %1 FROM freights WHERE %1 <> '' ORDER BY %1 COLLATE NOCASE")
                       .arg(column))) {
        while (query.next()) {
            values.append(query.value(0).toString());
        }
    }
    return values;
}
