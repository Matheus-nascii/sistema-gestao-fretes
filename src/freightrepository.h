#pragma once

#include "freight.h"

#include <QDate>
#include <QSqlDatabase>
#include <QStringList>
#include <QVector>

class QSqlQuery;

struct FreightFilter {
    QString search;
    QString status;
    bool periodEnabled = false;
    QDate dateFrom;
    QDate dateTo;
};

class FreightRepository {
public:
    explicit FreightRepository(const QSqlDatabase &database);

    QVector<Freight> findAll(const FreightFilter &filter, QString *errorMessage = nullptr) const;
    bool insert(Freight *freight, QString *errorMessage = nullptr) const;
    bool update(const Freight &freight, QString *errorMessage = nullptr) const;
    bool remove(qint64 id, QString *errorMessage = nullptr) const;
    // Baixa rápida: grava só status e data de entrega, de um ou vários fretes,
    // numa única transação. Data inválida = volta para "Em trânsito".
    bool setDeliveryStatus(const QVector<qint64> &ids, const QDate &deliveryDate,
                           QString *errorMessage = nullptr) const;
    QStringList distinctOrigins() const;
    QStringList distinctDestinations() const;

private:
    Freight fromQuery(const QSqlQuery &query) const;
    void bindFreight(QSqlQuery &query, const Freight &freight, bool includeId) const;
    QStringList distinctValues(const QString &column) const;

    QSqlDatabase m_database;
};
