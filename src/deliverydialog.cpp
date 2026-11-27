#include "deliverydialog.h"

#include "formatting.h"

#include <QDateEdit>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QVBoxLayout>

namespace {

constexpr int MaxListedFreights = 8;

QString freightSummary(const Freight &freight)
{
    const QString reference = freight.cte.isEmpty()
        ? QStringLiteral("Sem CTE")
        : QStringLiteral("CTE %1").arg(freight.cte);
    return QStringLiteral("%1  •  %2  •  %3 → %4")
        .arg(reference, freight.driver, freight.origin, freight.destination);
}

} // namespace

DeliveryDialog::DeliveryDialog(const QVector<Freight> &freights, QWidget *parent)
    : QDialog(parent)
{
    const int count = int(freights.size());
    setWindowTitle(count == 1 ? QStringLiteral("Dar baixa")
                              : QStringLiteral("Dar baixa em %1 fretes").arg(count));
    setMinimumWidth(480);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 16);
    layout->setSpacing(12);

    auto *title = new QLabel(count == 1 ? QStringLiteral("Confirmar entrega")
                                        : QStringLiteral("Confirmar entrega de %1 fretes").arg(count));
    title->setObjectName(QStringLiteral("dialogTitle"));
    layout->addWidget(title);

    QStringList lines;
    for (int i = 0; i < count; ++i) {
        const Freight &freight = freights.at(i);
        if (!m_latestLoadingDate.isValid() || freight.loadingDate > m_latestLoadingDate) {
            m_latestLoadingDate = freight.loadingDate;
        }
        if (i < MaxListedFreights) {
            lines.append(freightSummary(freight));
        }
    }
    if (count > MaxListedFreights) {
        lines.append(QStringLiteral("… e mais %1").arg(count - MaxListedFreights));
    }

    auto *list = new QLabel(lines.join(QLatin1Char('\n')));
    list->setObjectName(QStringLiteral("deliveryList"));
    list->setTextFormat(Qt::PlainText);
    list->setWordWrap(true);
    layout->addWidget(list);

    auto *dateRow = new QHBoxLayout;
    dateRow->setSpacing(10);
    dateRow->addWidget(new QLabel(QStringLiteral("Data da entrega")));
    m_date = new QDateEdit(QDate::currentDate());
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    dateRow->addWidget(m_date, 1);
    layout->addLayout(dateRow);

    auto *hint = new QLabel(QStringLiteral("Enter confirma  •  Esc cancela"));
    hint->setObjectName(QStringLiteral("mutedText"));
    layout->addWidget(hint);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *confirm = buttons->button(QDialogButtonBox::Ok);
    confirm->setText(QStringLiteral("✓ Confirmar baixa"));
    confirm->setObjectName(QStringLiteral("successButton"));
    confirm->setDefault(true);
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &DeliveryDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &DeliveryDialog::reject);
    layout->addWidget(buttons);

    m_date->setFocus();
}

QDate DeliveryDialog::deliveryDate() const
{
    return m_date->date();
}

void DeliveryDialog::accept()
{
    const QDate date = m_date->date();

    if (m_latestLoadingDate.isValid() && date < m_latestLoadingDate) {
        const auto choice = QMessageBox::question(
            this,
            QStringLiteral("Data de entrega anterior"),
            QStringLiteral("A data de entrega (%1) está antes do carregamento (%2).\n\n"
                           "Deseja salvar mesmo assim?")
                .arg(formatDate(date), formatDate(m_latestLoadingDate)),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (choice != QMessageBox::Yes) {
            return;
        }
    }

    if (date > QDate::currentDate()) {
        const auto choice = QMessageBox::question(
            this,
            QStringLiteral("Data no futuro"),
            QStringLiteral("A data de entrega (%1) ainda não chegou.\n\nDeseja salvar mesmo assim?")
                .arg(formatDate(date)),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (choice != QMessageBox::Yes) {
            return;
        }
    }

    QDialog::accept();
}
