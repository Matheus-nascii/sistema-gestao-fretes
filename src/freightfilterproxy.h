#pragma once

#include <QDate>
#include <QSortFilterProxyModel>
#include <QStringList>

// Filtra e ordena os fretes em memória (sem consultar o banco a cada tecla).
class FreightFilterProxy : public QSortFilterProxyModel {
public:
    explicit FreightFilterProxy(QObject *parent = nullptr);

    // Cada palavra digitada precisa aparecer (ex.: "souza betim").
    void setSearchText(const QString &text);
    // "" = todos, "EM_TRANSITO" ou "ENTREGUE".
    void setStatusFilter(const QString &status);
    void setPeriod(bool enabled, const QDate &from, const QDate &to);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QStringList m_terms;
    QString m_status;
    bool m_periodEnabled = false;
    QDate m_dateFrom;
    QDate m_dateTo;
};
