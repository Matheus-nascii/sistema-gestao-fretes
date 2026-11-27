#include "freighttablemodel.h"

#include "formatting.h"

#include <QBrush>
#include <QColor>

#include <utility>

namespace {

const QColor deliveredColor(22, 121, 75);  // #16794B
const QColor transitColor(180, 90, 0);     // #B45A00
const QColor negativeColor(201, 53, 53);   // #C93535

QVariant alignmentValue(Qt::Alignment alignment)
{
    return QVariant(alignment.toInt());
}

// Números (CTE, nota) ordenam como número: 126 antes de 1492.
QVariant numericTextSortValue(const QString &text)
{
    bool ok = false;
    const qlonglong number = text.toLongLong(&ok);
    return ok ? QStringLiteral("%1").arg(number, 15, 10, QLatin1Char('0')) : text;
}

QStringList sortedUnique(QStringList values)
{
    values.removeAll(QString());
    values.removeDuplicates();
    values.sort(Qt::CaseInsensitive);
    return values;
}

} // namespace

FreightTableModel::FreightTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    // Só o peso é definido; o restante da fonte vem da própria tabela.
    m_statusFont.setWeight(QFont::DemiBold);
}

int FreightTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

int FreightTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant FreightTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }

    const Freight &freight = m_rows.at(index.row());
    const int column = index.column();

    switch (role) {
    case Qt::DisplayRole:
        return displayText(freight, column);
    case Qt::TextAlignmentRole:
        switch (column) {
        case OriginColumn:
        case DestinationColumn:
        case DriverColumn:
            return alignmentValue(Qt::AlignLeft | Qt::AlignVCenter);
        case WeightColumn:
        case RevenueColumn:
        case DriverPayColumn:
        case MarginColumn:
            return alignmentValue(Qt::AlignRight | Qt::AlignVCenter);
        default:
            return alignmentValue(Qt::AlignCenter);
        }
    case Qt::ForegroundRole:
        if (column == StatusColumn) {
            return QBrush(freight.isDelivered() ? deliveredColor : transitColor);
        }
        if (column == MarginColumn) {
            return QBrush(freight.margin() < 0.0 ? negativeColor : deliveredColor);
        }
        return {};
    case Qt::FontRole:
        if (column == StatusColumn) {
            return m_statusFont;
        }
        return {};
    case Qt::ToolTipRole:
        return freight.notes.isEmpty() ? QVariant() : QVariant(freight.notes);
    case SortRole:
        return sortValue(freight, column);
    case IdRole:
        return freight.id;
    case SearchRole:
        return m_searchKeys.at(index.row());
    case DeliveredRole:
        return freight.isDelivered();
    case LoadingDateRole:
        return freight.loadingDate;
    default:
        return {};
    }
}

QVariant FreightTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }

    switch (section) {
    case LoadingDateColumn: return QStringLiteral("Carregamento");
    case CteColumn: return QStringLiteral("CTE");
    case InvoiceColumn: return QStringLiteral("Nota fiscal");
    case DeliveryDateColumn: return QStringLiteral("Entrega");
    case StatusColumn: return QStringLiteral("Status");
    case WeightColumn: return QStringLiteral("Peso (t)");
    case OriginColumn: return QStringLiteral("Origem");
    case DestinationColumn: return QStringLiteral("Destino");
    case PlateColumn: return QStringLiteral("Placa");
    case DriverColumn: return QStringLiteral("Motorista");
    case RevenueColumn: return QStringLiteral("Receita");
    case DriverPayColumn: return QStringLiteral("Pgto. motorista");
    case MarginColumn: return QStringLiteral("Margem");
    default: return {};
    }
}

void FreightTableModel::setFreights(const QVector<Freight> &freights)
{
    beginResetModel();
    m_rows = freights;
    m_searchKeys.clear();
    m_searchKeys.reserve(m_rows.size());
    for (const Freight &freight : std::as_const(m_rows)) {
        m_searchKeys.append(buildSearchKey(freight));
    }
    rebuildIdIndex();
    endResetModel();
}

const Freight &FreightTableModel::freightAt(int row) const
{
    return m_rows.at(row);
}

const Freight *FreightTableModel::freightById(qint64 id) const
{
    const int row = rowForId(id);
    return row >= 0 ? &m_rows.at(row) : nullptr;
}

int FreightTableModel::rowForId(qint64 id) const
{
    return m_rowById.value(id, -1);
}

void FreightTableModel::addFreight(const Freight &freight)
{
    // Entra no topo, igual à ordem do banco (mais recente primeiro).
    beginInsertRows(QModelIndex(), 0, 0);
    m_rows.prepend(freight);
    m_searchKeys.prepend(buildSearchKey(freight));
    rebuildIdIndex();
    endInsertRows();
}

void FreightTableModel::replaceFreight(const Freight &freight)
{
    const int row = rowForId(freight.id);
    if (row < 0) {
        return;
    }
    m_rows[row] = freight;
    m_searchKeys[row] = buildSearchKey(freight);
    notifyRowChanged(row);
}

void FreightTableModel::removeFreight(qint64 id)
{
    const int row = rowForId(id);
    if (row < 0) {
        return;
    }
    beginRemoveRows(QModelIndex(), row, row);
    m_rows.removeAt(row);
    m_searchKeys.removeAt(row);
    rebuildIdIndex();
    endRemoveRows();
}

void FreightTableModel::setDeliveryStatus(const QVector<qint64> &ids, const QDate &deliveryDate)
{
    const bool delivered = deliveryDate.isValid();
    for (const qint64 id : ids) {
        const int row = rowForId(id);
        if (row < 0) {
            continue;
        }
        Freight &freight = m_rows[row];
        freight.status = delivered ? QStringLiteral("ENTREGUE") : QStringLiteral("EM_TRANSITO");
        freight.deliveryDate = delivered ? deliveryDate : QDate();
        notifyRowChanged(row);
    }
}

QStringList FreightTableModel::distinctOrigins() const
{
    QStringList values;
    values.reserve(m_rows.size());
    for (const Freight &freight : m_rows) {
        values.append(freight.origin);
    }
    return sortedUnique(values);
}

QStringList FreightTableModel::distinctDestinations() const
{
    QStringList values;
    values.reserve(m_rows.size());
    for (const Freight &freight : m_rows) {
        values.append(freight.destination);
    }
    return sortedUnique(values);
}

QString FreightTableModel::displayText(const Freight &freight, int column) const
{
    switch (column) {
    case LoadingDateColumn:
        return formatDate(freight.loadingDate);
    case CteColumn:
        return freight.cte;
    case InvoiceColumn:
        return freight.invoice;
    case DeliveryDateColumn:
        return freight.deliveryDate.isValid() ? formatDate(freight.deliveryDate) : QStringLiteral("—");
    case StatusColumn:
        return freight.isDelivered() ? QStringLiteral("Entregue") : QStringLiteral("Em trânsito");
    case WeightColumn:
        return brazilLocale().toString(freight.weightKg / 1000.0, 'f', 3);
    case OriginColumn:
        return freight.origin;
    case DestinationColumn:
        return freight.destination;
    case PlateColumn:
        return freight.plate;
    case DriverColumn:
        return freight.driver;
    case RevenueColumn:
        return formatMoney(freight.revenueTotal());
    case DriverPayColumn:
        return formatMoney(freight.driverTotal());
    case MarginColumn:
        return formatMoney(freight.margin());
    default:
        return {};
    }
}

QVariant FreightTableModel::sortValue(const Freight &freight, int column) const
{
    switch (column) {
    case LoadingDateColumn:
        // Data + id: mesma ordem do banco (data mais recente e, no mesmo dia, o último cadastrado).
        return qlonglong(freight.loadingDate.toJulianDay()) * 100000000LL + freight.id;
    case DeliveryDateColumn:
        return freight.deliveryDate.isValid() ? qlonglong(freight.deliveryDate.toJulianDay()) : qlonglong(0);
    case StatusColumn:
        return freight.isDelivered() ? 1 : 0;
    case CteColumn:
        return numericTextSortValue(freight.cte);
    case InvoiceColumn:
        return numericTextSortValue(freight.invoice);
    case WeightColumn:
        return freight.weightKg;
    case RevenueColumn:
        return freight.revenueTotal();
    case DriverPayColumn:
        return freight.driverTotal();
    case MarginColumn:
        return freight.margin();
    default:
        return displayText(freight, column);
    }
}

QString FreightTableModel::buildSearchKey(const Freight &freight)
{
    QString plateWithoutSpaces = freight.plate;
    plateWithoutSpaces.remove(QLatin1Char(' '));
    plateWithoutSpaces.remove(QLatin1Char('-'));

    const QStringList parts = {
        freight.cte,
        freight.invoice,
        freight.origin,
        freight.destination,
        freight.plate,
        plateWithoutSpaces,
        freight.driver
    };
    return normalizedForSearch(parts.join(QLatin1Char('\n')));
}

void FreightTableModel::rebuildIdIndex()
{
    m_rowById.clear();
    m_rowById.reserve(m_rows.size());
    for (int row = 0; row < m_rows.size(); ++row) {
        m_rowById.insert(m_rows.at(row).id, row);
    }
}

void FreightTableModel::notifyRowChanged(int row)
{
    Q_EMIT dataChanged(index(row, 0), index(row, ColumnCount - 1));
}
