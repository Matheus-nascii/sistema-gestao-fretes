#include "freightfilterproxy.h"

#include "formatting.h"
#include "freighttablemodel.h"

#include <QtGlobal>

// Qt 6.10+: beginFilterChange()/endFilterChange() (invalidateFilter() ficou obsoleto).
// Qt 6.9: beginFilterChange() + invalidateFilter(). Versões anteriores: só invalidateFilter().
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
#define BIEGAI_BEGIN_FILTER_CHANGE() beginFilterChange()
#define BIEGAI_END_FILTER_CHANGE() endFilterChange(QSortFilterProxyModel::Direction::Rows)
#elif QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
#define BIEGAI_BEGIN_FILTER_CHANGE() beginFilterChange()
#define BIEGAI_END_FILTER_CHANGE() invalidateFilter()
#else
#define BIEGAI_BEGIN_FILTER_CHANGE() static_cast<void>(0)
#define BIEGAI_END_FILTER_CHANGE() invalidateFilter()
#endif

FreightFilterProxy::FreightFilterProxy(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setSortRole(FreightTableModel::SortRole);
    setSortCaseSensitivity(Qt::CaseInsensitive);
    setSortLocaleAware(true);
    setDynamicSortFilter(true);
}

void FreightFilterProxy::setSearchText(const QString &text)
{
    const QStringList terms = normalizedForSearch(text).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (terms == m_terms) {
        return;
    }
    BIEGAI_BEGIN_FILTER_CHANGE();
    m_terms = terms;
    BIEGAI_END_FILTER_CHANGE();
}

void FreightFilterProxy::setStatusFilter(const QString &status)
{
    if (status == m_status) {
        return;
    }
    BIEGAI_BEGIN_FILTER_CHANGE();
    m_status = status;
    BIEGAI_END_FILTER_CHANGE();
}

void FreightFilterProxy::setPeriod(bool enabled, const QDate &from, const QDate &to)
{
    if (enabled == m_periodEnabled && from == m_dateFrom && to == m_dateTo) {
        return;
    }
    BIEGAI_BEGIN_FILTER_CHANGE();
    m_periodEnabled = enabled;
    m_dateFrom = from;
    m_dateTo = to;
    BIEGAI_END_FILTER_CHANGE();
}

bool FreightFilterProxy::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);

    if (!m_status.isEmpty()) {
        const bool delivered = index.data(FreightTableModel::DeliveredRole).toBool();
        if (delivered != (m_status == QStringLiteral("ENTREGUE"))) {
            return false;
        }
    }

    if (m_periodEnabled) {
        const QDate loadingDate = index.data(FreightTableModel::LoadingDateRole).toDate();
        if (!loadingDate.isValid() || loadingDate < m_dateFrom || loadingDate > m_dateTo) {
            return false;
        }
    }

    if (!m_terms.isEmpty()) {
        const QString searchKey = index.data(FreightTableModel::SearchRole).toString();
        for (const QString &term : m_terms) {
            if (!searchKey.contains(term)) {
                return false;
            }
        }
    }

    return true;
}
