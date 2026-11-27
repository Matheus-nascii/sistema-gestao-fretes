#pragma once

#include "freight.h"

#include <QAbstractTableModel>
#include <QFont>
#include <QHash>
#include <QStringList>
#include <QVector>

// Guarda todos os fretes em memória e entrega para a tabela somente o que está
// visível na tela. Quando um frete muda (ex.: baixa), apenas aquela linha é
// avisada à tabela, em vez de recriar a tabela inteira.
class FreightTableModel : public QAbstractTableModel {
public:
    enum Column {
        LoadingDateColumn = 0,
        CteColumn,
        InvoiceColumn,
        DeliveryDateColumn,
        StatusColumn,
        WeightColumn,
        OriginColumn,
        DestinationColumn,
        PlateColumn,
        DriverColumn,
        RevenueColumn,
        DriverPayColumn,
        MarginColumn,
        ColumnCount
    };

    enum Role {
        SortRole = Qt::UserRole + 1,
        IdRole,
        SearchRole,
        DeliveredRole,
        LoadingDateRole
    };

    explicit FreightTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void setFreights(const QVector<Freight> &freights);
    const Freight &freightAt(int row) const;
    const Freight *freightById(qint64 id) const;
    int rowForId(qint64 id) const;

    void addFreight(const Freight &freight);
    void replaceFreight(const Freight &freight);
    void removeFreight(qint64 id);
    // Data válida = entregue nessa data. Data inválida = volta para em trânsito.
    void setDeliveryStatus(const QVector<qint64> &ids, const QDate &deliveryDate);

    QStringList distinctOrigins() const;
    QStringList distinctDestinations() const;

private:
    QString displayText(const Freight &freight, int column) const;
    QVariant sortValue(const Freight &freight, int column) const;
    static QString buildSearchKey(const Freight &freight);
    void rebuildIdIndex();
    void notifyRowChanged(int row);

    QVector<Freight> m_rows;
    QVector<QString> m_searchKeys;
    QHash<qint64, int> m_rowById;
    QFont m_statusFont;
};
