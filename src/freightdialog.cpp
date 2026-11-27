#include "freightdialog.h"

#include "formatting.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QGuiApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStringListModel>
#include <QStyle>
#include <QVBoxLayout>

namespace {

QCompleter *createCompleter(const QStringList &values, QObject *parent)
{
    auto *completer = new QCompleter(parent);
    completer->setModel(new QStringListModel(values, completer));
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    completer->setCompletionMode(QCompleter::PopupCompletion);
    return completer;
}

QString modeLabel(const QString &mode)
{
    return mode == QStringLiteral("VALOR_FECHADO")
        ? QStringLiteral("Valor fechado")
        : QStringLiteral("Por tonelada");
}

} // namespace

FreightDialog::FreightDialog(const QStringList &origins, const QStringList &destinations, QWidget *parent)
    : QDialog(parent)
{
    buildInterface(origins, destinations);
    setWindowTitle(QStringLiteral("Novo frete"));
    setWindowFlag(Qt::WindowMinimizeButtonHint, true);
    setWindowFlag(Qt::WindowMaximizeButtonHint, true);
    setSizeGripEnabled(true);
    setMinimumSize(640, 480);

    QScreen *currentScreen = parent ? parent->screen() : QGuiApplication::primaryScreen();
    if (currentScreen) {
        const QRect available = currentScreen->availableGeometry();
        const int targetWidth = qMax(640, qMin(820, available.width() - 80));
        const int targetHeight = qMax(480, qMin(680, available.height() - 100));
        resize(targetWidth, targetHeight);
    } else {
        resize(780, 620);
    }
}

void FreightDialog::setFreight(const Freight &freight)
{
    m_freight = freight;
    setWindowTitle(freight.id > 0 ? QStringLiteral("Editar frete") : QStringLiteral("Novo frete"));

    m_loadingDate->setDate(freight.loadingDate.isValid() ? freight.loadingDate : QDate::currentDate());
    m_cte->setText(freight.cte);
    m_invoice->setText(freight.invoice);
    m_delivered->setChecked(freight.isDelivered());
    m_deliveryDate->setDate(freight.deliveryDate.isValid() ? freight.deliveryDate : QDate::currentDate());
    m_weightTons->setValue(freight.weightKg / 1000.0);
    m_origin->setText(freight.origin);
    m_destination->setText(freight.destination);
    m_plate->setText(freight.plate);
    m_driver->setText(freight.driver);

    const int revenueIndex = m_revenueMode->findData(freight.revenueMode);
    m_revenueMode->setCurrentIndex(revenueIndex >= 0 ? revenueIndex : 0);
    m_revenueInput->setValue(freight.revenueInput);
    const int driverIndex = m_driverMode->findData(freight.driverMode);
    m_driverMode->setCurrentIndex(driverIndex >= 0 ? driverIndex : 0);
    m_driverInput->setValue(freight.driverInput);
    m_notes->setPlainText(freight.notes);

    updateDeliveryState();
    updatePricingLabels();
    updatePreview();
}

Freight FreightDialog::freight() const
{
    return m_freight;
}

void FreightDialog::accept()
{
    const QString origin = m_origin->text().trimmed();
    const QString destination = m_destination->text().trimmed();
    const QString driver = m_driver->text().trimmed();
    const QString revenueMode = m_revenueMode->currentData().toString();
    const QString driverMode = m_driverMode->currentData().toString();

    if (origin.isEmpty() || destination.isEmpty() || driver.isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("Campos obrigatórios"),
                             QStringLiteral("Preencha origem, destino e motorista."));
        return;
    }
    if (m_weightTons->value() <= 0.0
        && (revenueMode == QStringLiteral("POR_TONELADA")
            || driverMode == QStringLiteral("POR_TONELADA"))) {
        QMessageBox::warning(this,
                             QStringLiteral("Peso necessário"),
                             QStringLiteral("Informe o peso quando algum valor for calculado por tonelada."));
        return;
    }
    if (m_delivered->isChecked() && m_deliveryDate->date() < m_loadingDate->date()) {
        const auto choice = QMessageBox::question(
            this,
            QStringLiteral("Data de entrega anterior"),
            QStringLiteral("A data de entrega está antes do carregamento. Deseja salvar mesmo assim?"));
        if (choice != QMessageBox::Yes) {
            return;
        }
    }

    m_freight.loadingDate = m_loadingDate->date();
    m_freight.cte = m_cte->text().trimmed();
    m_freight.invoice = m_invoice->text().trimmed();
    m_freight.status = m_delivered->isChecked()
        ? QStringLiteral("ENTREGUE")
        : QStringLiteral("EM_TRANSITO");
    m_freight.deliveryDate = m_delivered->isChecked() ? m_deliveryDate->date() : QDate();
    m_freight.weightKg = m_weightTons->value() * 1000.0;
    m_freight.origin = origin;
    m_freight.destination = destination;
    m_freight.plate = m_plate->text().trimmed().toUpper();
    m_freight.driver = driver;
    m_freight.revenueMode = revenueMode;
    m_freight.revenueInput = m_revenueInput->value();
    m_freight.driverMode = driverMode;
    m_freight.driverInput = m_driverInput->value();
    m_freight.notes = m_notes->toPlainText().trimmed();
    QDialog::accept();
}

void FreightDialog::buildInterface(const QStringList &origins, const QStringList &destinations)
{
    auto *dialogLayout = new QVBoxLayout(this);
    dialogLayout->setContentsMargins(0, 0, 0, 0);
    dialogLayout->setSpacing(0);

    auto *scrollArea = new QScrollArea;
    scrollArea->setObjectName(QStringLiteral("dialogScroll"));
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("dialogContent"));
    auto *mainLayout = new QVBoxLayout(content);
    mainLayout->setContentsMargins(24, 20, 24, 20);
    mainLayout->setSpacing(16);

    scrollArea->setWidget(content);
    dialogLayout->addWidget(scrollArea, 1);

    auto *title = new QLabel(QStringLiteral("Dados do frete"));
    title->setObjectName(QStringLiteral("dialogTitle"));
    auto *subtitle = new QLabel(QStringLiteral("Os totais e a margem são atualizados automaticamente."));
    subtitle->setObjectName(QStringLiteral("mutedText"));
    mainLayout->addWidget(title);
    mainLayout->addWidget(subtitle);

    auto *formFrame = new QFrame;
    formFrame->setObjectName(QStringLiteral("formPanel"));
    auto *form = new QGridLayout(formFrame);
    form->setContentsMargins(20, 20, 20, 20);
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(12);

    m_loadingDate = new QDateEdit(QDate::currentDate());
    m_loadingDate->setCalendarPopup(true);
    m_loadingDate->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    m_cte = new QLineEdit;
    m_invoice = new QLineEdit;
    m_delivered = new QCheckBox(QStringLiteral("Carga entregue"));
    m_deliveryDate = new QDateEdit(QDate::currentDate());
    m_deliveryDate->setCalendarPopup(true);
    m_deliveryDate->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    m_weightTons = new QDoubleSpinBox;
    m_weightTons->setDecimals(3);
    m_weightTons->setRange(0.0, 999.999);
    m_weightTons->setSuffix(QStringLiteral(" t"));
    m_weightTons->setSingleStep(0.1);

    m_origin = new QLineEdit;
    m_origin->setCompleter(createCompleter(origins, m_origin));
    m_destination = new QLineEdit;
    m_destination->setCompleter(createCompleter(destinations, m_destination));
    m_plate = new QLineEdit;
    m_plate->setMaxLength(12);
    m_plate->setPlaceholderText(QStringLiteral("ABC 1D23"));
    m_driver = new QLineEdit;

    int row = 0;
    form->addWidget(new QLabel(QStringLiteral("Data do carregamento*")), row, 0);
    form->addWidget(m_loadingDate, row, 1);
    form->addWidget(new QLabel(QStringLiteral("CTE")), row, 2);
    form->addWidget(m_cte, row, 3);
    ++row;
    form->addWidget(new QLabel(QStringLiteral("Nota fiscal")), row, 0);
    form->addWidget(m_invoice, row, 1);
    form->addWidget(new QLabel(QStringLiteral("Peso carregado")), row, 2);
    form->addWidget(m_weightTons, row, 3);
    ++row;
    form->addWidget(new QLabel(QStringLiteral("Origem*")), row, 0);
    form->addWidget(m_origin, row, 1);
    form->addWidget(new QLabel(QStringLiteral("Destino*")), row, 2);
    form->addWidget(m_destination, row, 3);
    ++row;
    form->addWidget(new QLabel(QStringLiteral("Placa")), row, 0);
    form->addWidget(m_plate, row, 1);
    form->addWidget(new QLabel(QStringLiteral("Motorista*")), row, 2);
    form->addWidget(m_driver, row, 3);
    ++row;
    form->addWidget(m_delivered, row, 0, 1, 2);
    form->addWidget(new QLabel(QStringLiteral("Data da entrega")), row, 2);
    form->addWidget(m_deliveryDate, row, 3);
    form->setColumnStretch(1, 1);
    form->setColumnStretch(3, 1);
    mainLayout->addWidget(formFrame);

    auto *pricingFrame = new QFrame;
    pricingFrame->setObjectName(QStringLiteral("formPanel"));
    auto *pricing = new QGridLayout(pricingFrame);
    pricing->setContentsMargins(20, 18, 20, 18);
    pricing->setHorizontalSpacing(18);
    pricing->setVerticalSpacing(10);

    auto *pricingTitle = new QLabel(QStringLiteral("Valores"));
    pricingTitle->setObjectName(QStringLiteral("sectionTitle"));
    pricing->addWidget(pricingTitle, 0, 0, 1, 4);

    m_revenueMode = new QComboBox;
    m_revenueMode->addItem(modeLabel(QStringLiteral("POR_TONELADA")), QStringLiteral("POR_TONELADA"));
    m_revenueMode->addItem(modeLabel(QStringLiteral("VALOR_FECHADO")), QStringLiteral("VALOR_FECHADO"));
    m_revenueInput = new QDoubleSpinBox;
    m_revenueInput->setDecimals(2);
    m_revenueInput->setRange(0.0, 99999999.99);
    m_revenueInput->setPrefix(QStringLiteral("R$ "));
    m_revenueInputLabel = new QLabel;

    m_driverMode = new QComboBox;
    m_driverMode->addItem(modeLabel(QStringLiteral("POR_TONELADA")), QStringLiteral("POR_TONELADA"));
    m_driverMode->addItem(modeLabel(QStringLiteral("VALOR_FECHADO")), QStringLiteral("VALOR_FECHADO"));
    m_driverInput = new QDoubleSpinBox;
    m_driverInput->setDecimals(2);
    m_driverInput->setRange(0.0, 99999999.99);
    m_driverInput->setPrefix(QStringLiteral("R$ "));
    m_driverInputLabel = new QLabel;

    pricing->addWidget(new QLabel(QStringLiteral("Cobrança da Biegai")), 1, 0);
    pricing->addWidget(m_revenueMode, 1, 1);
    pricing->addWidget(m_revenueInputLabel, 1, 2);
    pricing->addWidget(m_revenueInput, 1, 3);
    pricing->addWidget(new QLabel(QStringLiteral("Pagamento do motorista")), 2, 0);
    pricing->addWidget(m_driverMode, 2, 1);
    pricing->addWidget(m_driverInputLabel, 2, 2);
    pricing->addWidget(m_driverInput, 2, 3);
    pricing->setColumnStretch(1, 1);
    pricing->setColumnStretch(3, 1);
    mainLayout->addWidget(pricingFrame);

    auto *previewLayout = new QHBoxLayout;
    m_revenuePreview = new QLabel;
    m_driverPreview = new QLabel;
    m_marginPreview = new QLabel;
    for (QLabel *label : {m_revenuePreview, m_driverPreview, m_marginPreview}) {
        label->setObjectName(QStringLiteral("calculationPreview"));
        label->setAlignment(Qt::AlignCenter);
        previewLayout->addWidget(label);
    }
    mainLayout->addLayout(previewLayout);

    m_notes = new QPlainTextEdit;
    m_notes->setPlaceholderText(QStringLiteral("Observações opcionais"));
    m_notes->setMaximumHeight(80);
    mainLayout->addWidget(m_notes);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText(QStringLiteral("Salvar frete"));
    buttons->button(QDialogButtonBox::Save)->setObjectName(QStringLiteral("primaryButton"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &FreightDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &FreightDialog::reject);

    auto *footer = new QWidget;
    footer->setObjectName(QStringLiteral("dialogFooter"));
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(24, 10, 24, 14);
    footerLayout->addWidget(buttons);
    dialogLayout->addWidget(footer);

    connect(m_delivered, &QCheckBox::toggled, this, [this] { updateDeliveryState(); });
    connect(m_revenueMode, &QComboBox::currentIndexChanged, this, [this] {
        updatePricingLabels();
        updatePreview();
    });
    connect(m_driverMode, &QComboBox::currentIndexChanged, this, [this] {
        updatePricingLabels();
        updatePreview();
    });
    connect(m_weightTons, &QDoubleSpinBox::valueChanged, this, [this] { updatePreview(); });
    connect(m_revenueInput, &QDoubleSpinBox::valueChanged, this, [this] { updatePreview(); });
    connect(m_driverInput, &QDoubleSpinBox::valueChanged, this, [this] { updatePreview(); });

    updateDeliveryState();
    updatePricingLabels();
    updatePreview();
}

void FreightDialog::updateDeliveryState()
{
    m_deliveryDate->setEnabled(m_delivered->isChecked());
}

void FreightDialog::updatePricingLabels()
{
    m_revenueInputLabel->setText(m_revenueMode->currentData().toString() == QStringLiteral("POR_TONELADA")
                                     ? QStringLiteral("Tarifa Biegai (R$/t)")
                                     : QStringLiteral("Receita fechada"));
    m_driverInputLabel->setText(m_driverMode->currentData().toString() == QStringLiteral("POR_TONELADA")
                                    ? QStringLiteral("Tarifa motorista (R$/t)")
                                    : QStringLiteral("Pagamento fechado"));
}

void FreightDialog::updatePreview()
{
    const double weightKg = m_weightTons->value() * 1000.0;
    const PricingMode revenueMode = m_revenueMode->currentData().toString() == QStringLiteral("VALOR_FECHADO")
        ? PricingMode::Fixed
        : PricingMode::PerTon;
    const PricingMode driverMode = m_driverMode->currentData().toString() == QStringLiteral("VALOR_FECHADO")
        ? PricingMode::Fixed
        : PricingMode::PerTon;
    const double revenue = calculateTotal(weightKg, m_revenueInput->value(), revenueMode);
    const double driver = calculateTotal(weightKg, m_driverInput->value(), driverMode);
    const double margin = roundMoney(revenue - driver);

    m_revenuePreview->setText(QStringLiteral("Receita\n%1").arg(money(revenue)));
    m_driverPreview->setText(QStringLiteral("Motorista\n%1").arg(money(driver)));
    m_marginPreview->setText(QStringLiteral("Margem\n%1").arg(money(margin)));
    m_marginPreview->setProperty("negative", margin < 0.0);
    m_marginPreview->style()->unpolish(m_marginPreview);
    m_marginPreview->style()->polish(m_marginPreview);
}

QString FreightDialog::money(double value) const
{
    return formatMoney(value);
}
