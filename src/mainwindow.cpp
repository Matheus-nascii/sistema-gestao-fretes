#include "mainwindow.h"

#include "deliverydialog.h"
#include "formatting.h"
#include "freightdialog.h"
#include "freightfilterproxy.h"
#include "freighttablemodel.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QStatusBar>
#include <QStringConverter>
#include <QStyle>
#include <QTableView>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace {

using Col = FreightTableModel;

QFrame *createKpiCard(const QString &caption, QLabel **valueLabel, QWidget *parent)
{
    auto *card = new QFrame(parent);
    card->setObjectName(QStringLiteral("kpiCard"));
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 14, 18, 14);
    layout->setSpacing(3);

    auto *captionLabel = new QLabel(caption, card);
    captionLabel->setObjectName(QStringLiteral("kpiCaption"));
    *valueLabel = new QLabel(QStringLiteral("—"), card);
    (*valueLabel)->setObjectName(QStringLiteral("kpiValue"));
    layout->addWidget(captionLabel);
    layout->addWidget(*valueLabel);
    return card;
}

QString freightReference(const Freight &freight)
{
    return !freight.cte.isEmpty()
        ? QStringLiteral("CTE %1").arg(freight.cte)
        : QStringLiteral("frete de %1").arg(freight.driver);
}

} // namespace

MainWindow::MainWindow(const QSqlDatabase &database, QWidget *parent)
    : QMainWindow(parent)
    , m_repository(database)
{
    m_model = new FreightTableModel(this);
    m_proxy = new FreightFilterProxy(this);
    m_proxy->setSourceModel(m_model);

    createActions();
    buildInterface();
    loadStyleSheet();
    configureColumns();
    reloadFromDatabase();
}

void MainWindow::createActions()
{
    m_deliverAction = new QAction(QStringLiteral("✓ Dar baixa"), this);
    m_deliverAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));
    m_deliverAction->setShortcutContext(Qt::WindowShortcut);
    addAction(m_deliverAction);
    connect(m_deliverAction, &QAction::triggered, this, [this] { deliverSelected(); });

    m_undoDeliveryAction = new QAction(QStringLiteral("Voltar para \"Em trânsito\""), this);
    connect(m_undoDeliveryAction, &QAction::triggered, this, [this] { returnSelectedToTransit(); });

    m_editAction = new QAction(QStringLiteral("Editar…"), this);
    connect(m_editAction, &QAction::triggered, this, [this] { editSelectedFreight(); });

    // Delete só vale com a tabela em foco (não apaga frete enquanto digita na busca).
    m_deleteAction = new QAction(QStringLiteral("Excluir"), this);
    m_deleteAction->setShortcut(QKeySequence(QKeySequence::Delete));
    m_deleteAction->setShortcutContext(Qt::WidgetShortcut);
    connect(m_deleteAction, &QAction::triggered, this, [this] { deleteSelectedFreight(); });

    m_newAction = new QAction(QStringLiteral("Novo frete"), this);
    m_newAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+N")));
    addAction(m_newAction);
    connect(m_newAction, &QAction::triggered, this, [this] { createFreight(); });

    m_findAction = new QAction(QStringLiteral("Buscar"), this);
    m_findAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+F")));
    addAction(m_findAction);
    connect(m_findAction, &QAction::triggered, this, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });

    m_reloadAction = new QAction(QStringLiteral("Recarregar do banco"), this);
    m_reloadAction->setShortcut(QKeySequence(QStringLiteral("F5")));
    addAction(m_reloadAction);
    connect(m_reloadAction, &QAction::triggered, this, [this] { reloadFromDatabase(); });
}

void MainWindow::buildInterface()
{
    setWindowTitle(QStringLiteral("Biegai Osnildo • Controle de Fretes"));
    setMinimumSize(820, 520);
    QScreen *currentScreen = screen() ? screen() : QGuiApplication::primaryScreen();
    if (currentScreen) {
        const QRect available = currentScreen->availableGeometry();
        const int targetWidth = qMax(820, qMin(1520, available.width() - 80));
        const int targetHeight = qMax(520, qMin(900, available.height() - 80));
        resize(targetWidth, targetHeight);
    } else {
        resize(1280, 720);
    }

    auto *central = new QWidget;
    auto *mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(24, 20, 24, 18);
    mainLayout->setSpacing(15);
    setCentralWidget(central);

    auto *headerLayout = new QHBoxLayout;
    auto *titlesLayout = new QVBoxLayout;
    auto *title = new QLabel(QStringLiteral("Controle de Fretes"));
    title->setObjectName(QStringLiteral("pageTitle"));
    auto *subtitle = new QLabel(QStringLiteral("Biegai Osnildo • operação, pagamentos e margem em um só lugar"));
    subtitle->setObjectName(QStringLiteral("mutedText"));
    titlesLayout->addWidget(title);
    titlesLayout->addWidget(subtitle);
    headerLayout->addLayout(titlesLayout);
    headerLayout->addStretch();

    auto *exportButton = new QPushButton(QStringLiteral("Exportar CSV"));
    exportButton->setObjectName(QStringLiteral("secondaryButton"));
    auto *newButton = new QPushButton(QStringLiteral("+ Novo frete"));
    newButton->setObjectName(QStringLiteral("primaryButton"));
    newButton->setToolTip(QStringLiteral("Atalho: Ctrl+N"));
    headerLayout->addWidget(exportButton);
    headerLayout->addWidget(newButton);
    mainLayout->addLayout(headerLayout);

    auto *kpiLayout = new QHBoxLayout;
    kpiLayout->setSpacing(12);
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Fretes encontrados"), &m_totalKpi, central));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Em trânsito"), &m_transitKpi, central));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Receita"), &m_revenueKpi, central));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Pago aos motoristas"), &m_driverKpi, central));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Margem bruta"), &m_marginKpi, central));
    mainLayout->addLayout(kpiLayout);

    auto *filterFrame = new QFrame;
    filterFrame->setObjectName(QStringLiteral("filterBar"));
    auto *filterLayout = new QHBoxLayout(filterFrame);
    filterLayout->setContentsMargins(14, 10, 14, 10);
    filterLayout->setSpacing(10);

    m_search = new QLineEdit;
    m_search->setPlaceholderText(QStringLiteral("Buscar CTE, NF, motorista, placa, origem ou destino...  (Ctrl+F)"));
    m_search->setClearButtonEnabled(true);
    m_status = new QComboBox;
    m_status->addItem(QStringLiteral("Todos os status"), QString());
    m_status->addItem(QStringLiteral("Em trânsito"), QStringLiteral("EM_TRANSITO"));
    m_status->addItem(QStringLiteral("Entregues"), QStringLiteral("ENTREGUE"));
    m_periodEnabled = new QCheckBox(QStringLiteral("Filtrar período"));
    m_dateFrom = new QDateEdit(QDate::currentDate().addMonths(-1));
    m_dateFrom->setCalendarPopup(true);
    m_dateFrom->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    m_dateTo = new QDateEdit(QDate::currentDate());
    m_dateTo->setCalendarPopup(true);
    m_dateTo->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    m_dateFrom->setEnabled(false);
    m_dateTo->setEnabled(false);

    filterLayout->addWidget(m_search, 1);
    filterLayout->addWidget(m_status);
    filterLayout->addWidget(m_periodEnabled);
    filterLayout->addWidget(m_dateFrom);
    filterLayout->addWidget(new QLabel(QStringLiteral("até")));
    filterLayout->addWidget(m_dateTo);
    mainLayout->addWidget(filterFrame);

    auto *tableHeader = new QHBoxLayout;
    auto *sectionTitle = new QLabel(QStringLiteral("Fretes"));
    sectionTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_resultCount = new QLabel;
    m_resultCount->setObjectName(QStringLiteral("mutedText"));
    m_deliverButton = new QPushButton(QStringLiteral("✓ Dar baixa"));
    m_deliverButton->setObjectName(QStringLiteral("successButton"));
    m_deliverButton->setToolTip(QStringLiteral("Marca os fretes selecionados como entregues. Atalho: Ctrl+B"));
    m_editButton = new QPushButton(QStringLiteral("Editar"));
    m_deleteButton = new QPushButton(QStringLiteral("Excluir"));
    m_deleteButton->setObjectName(QStringLiteral("dangerButton"));
    tableHeader->addWidget(sectionTitle);
    tableHeader->addWidget(m_resultCount);
    tableHeader->addStretch();
    tableHeader->addWidget(m_deliverButton);
    tableHeader->addWidget(m_editButton);
    tableHeader->addWidget(m_deleteButton);
    mainLayout->addLayout(tableHeader);

    m_table = new QTableView;
    m_table->setModel(m_proxy);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setWordWrap(false);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_table->verticalHeader()->setDefaultSectionSize(38);
    m_table->horizontalHeader()->setHighlightSections(false);
    // Ordem padrão: carregamento mais recente primeiro (as cargas em trânsito ficam no topo).
    m_table->horizontalHeader()->setSortIndicator(Col::LoadingDateColumn, Qt::DescendingOrder);
    m_table->setSortingEnabled(true);
    m_table->addAction(m_deleteAction);
    mainLayout->addWidget(m_table, 1);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(150);

    connect(newButton, &QPushButton::clicked, this, [this] { createFreight(); });
    connect(exportButton, &QPushButton::clicked, this, [this] { exportCsv(); });
    connect(m_deliverButton, &QPushButton::clicked, this, [this] { deliverSelected(); });
    connect(m_editButton, &QPushButton::clicked, this, [this] { editSelectedFreight(); });
    connect(m_deleteButton, &QPushButton::clicked, this, [this] { deleteSelectedFreight(); });

    // Duplo clique ou Enter na linha: editar aquele frete.
    connect(m_table, &QAbstractItemView::activated, this, [this](const QModelIndex &index) {
        editFreight(index.data(FreightTableModel::IdRole).toLongLong());
    });
    connect(m_table, &QWidget::customContextMenuRequested, this, [this](const QPoint &position) {
        showContextMenu(position);
    });
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateActions(); });

    connect(m_search, &QLineEdit::textChanged, m_searchTimer, qOverload<>(&QTimer::start));
    connect(m_searchTimer, &QTimer::timeout, this, [this] { applyFilters(); });
    // Enter na busca: já seleciona o primeiro resultado (aí é só Ctrl+B).
    connect(m_search, &QLineEdit::returnPressed, this, [this] {
        m_searchTimer->stop();
        applyFilters();
        focusFirstResult();
    });
    connect(m_status, &QComboBox::currentIndexChanged, this, [this] { applyFilters(); });
    connect(m_periodEnabled, &QCheckBox::toggled, this, [this](bool enabled) {
        m_dateFrom->setEnabled(enabled);
        m_dateTo->setEnabled(enabled);
        applyFilters();
    });
    connect(m_dateFrom, &QDateEdit::dateChanged, this, [this] {
        if (m_periodEnabled->isChecked()) {
            applyFilters();
        }
    });
    connect(m_dateTo, &QDateEdit::dateChanged, this, [this] {
        if (m_periodEnabled->isChecked()) {
            applyFilters();
        }
    });

    statusBar()->showMessage(QStringLiteral("Pronto"));
}

void MainWindow::loadStyleSheet()
{
    QFile file(QStringLiteral(":/styles/app.qss"));
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStyleSheet(QString::fromUtf8(file.readAll()));
    }
}

void MainWindow::configureColumns()
{
    // Larguras calculadas uma única vez a partir de textos-modelo.
    // (Antes, "ResizeToContents" fazia o Qt medir todas as células a cada atualização.)
    m_table->ensurePolished();
    QHeaderView *header = m_table->horizontalHeader();
    header->ensurePolished();
    header->setStretchLastSection(false);
    header->setMinimumSectionSize(60);
    header->setSectionResizeMode(QHeaderView::Interactive);

    const QFont bodyFont = m_table->font();
    QFont boldFont = bodyFont;
    boldFont.setWeight(QFont::DemiBold);
    QFont headerFont = header->font();
    headerFont.setBold(true);
    const QFontMetrics bodyMetrics(bodyFont);
    const QFontMetrics boldMetrics(boldFont);
    const QFontMetrics headerMetrics(headerFont);

    struct ColumnSample {
        int column;
        QString sample;
        bool bold;
    };
    const ColumnSample samples[] = {
        {Col::LoadingDateColumn, QStringLiteral("00/00/0000"), false},
        {Col::CteColumn, QStringLiteral("000000"), false},
        {Col::InvoiceColumn, QStringLiteral("0000000"), false},
        {Col::DeliveryDateColumn, QStringLiteral("00/00/0000"), false},
        {Col::StatusColumn, QStringLiteral("Em trânsito"), true},
        {Col::WeightColumn, QStringLiteral("000,000"), false},
        {Col::PlateColumn, QStringLiteral("AAA 0A00"), false},
        {Col::RevenueColumn, QStringLiteral("R$ 00.000,00"), false},
        {Col::DriverPayColumn, QStringLiteral("R$ 00.000,00"), false},
        {Col::MarginColumn, QStringLiteral("R$ 00.000,00"), false},
    };

    constexpr int cellPadding = 28;   // espaço interno da célula
    constexpr int headerPadding = 40; // espaço do cabeçalho + seta de ordenação
    for (const ColumnSample &sample : samples) {
        const QString headerText = m_model->headerData(sample.column, Qt::Horizontal, Qt::DisplayRole).toString();
        const QFontMetrics &metrics = sample.bold ? boldMetrics : bodyMetrics;
        const int contentWidth = metrics.horizontalAdvance(sample.sample) + cellPadding;
        const int headerWidth = headerMetrics.horizontalAdvance(headerText) + headerPadding;
        header->resizeSection(sample.column, qMax(contentWidth, headerWidth));
    }

    for (const int column : {int(Col::OriginColumn), int(Col::DestinationColumn), int(Col::DriverColumn)}) {
        header->setSectionResizeMode(column, QHeaderView::Stretch);
    }

    // Campos de data do filtro: espaço para "dd/MM/aaaa" + botão do calendário (antes cortava o ano).
    for (QDateEdit *dateEdit : {m_dateFrom, m_dateTo}) {
        dateEdit->ensurePolished();
        dateEdit->setMinimumWidth(dateEdit->fontMetrics().horizontalAdvance(QStringLiteral("00/00/0000")) + 64);
    }
}

void MainWindow::reloadFromDatabase()
{
    QString error;
    const QVector<Freight> freights = m_repository.findAll(FreightFilter(), &error);
    if (!error.isEmpty()) {
        showRepositoryError(QStringLiteral("Não foi possível carregar os fretes"), error);
        return;
    }

    m_model->setFreights(freights);
    refreshSummary();
    statusBar()->showMessage(QStringLiteral("Dados carregados"), 2500);
}

void MainWindow::applyFilters()
{
    m_proxy->setSearchText(m_search->text());
    m_proxy->setStatusFilter(m_status->currentData().toString());
    m_proxy->setPeriod(m_periodEnabled->isChecked(), m_dateFrom->date(), m_dateTo->date());
    refreshSummary();
}

void MainWindow::refreshSummary()
{
    int transit = 0;
    double revenue = 0.0;
    double driver = 0.0;
    const int count = m_proxy->rowCount();
    for (int row = 0; row < count; ++row) {
        const QModelIndex source = m_proxy->mapToSource(m_proxy->index(row, 0));
        const Freight &freight = m_model->freightAt(source.row());
        if (!freight.isDelivered()) {
            ++transit;
        }
        revenue += freight.revenueTotal();
        driver += freight.driverTotal();
    }

    m_totalKpi->setText(QString::number(count));
    m_transitKpi->setText(QString::number(transit));
    m_revenueKpi->setText(formatMoney(roundMoney(revenue)));
    m_driverKpi->setText(formatMoney(roundMoney(driver)));
    m_marginKpi->setText(formatMoney(roundMoney(revenue - driver)));
    m_marginKpi->setProperty("negative", revenue - driver < 0.0);
    m_marginKpi->style()->unpolish(m_marginKpi);
    m_marginKpi->style()->polish(m_marginKpi);

    const bool invalidPeriod = m_periodEnabled->isChecked() && m_dateFrom->date() > m_dateTo->date();
    m_resultCount->setText(invalidPeriod ? QStringLiteral("Período inválido")
                                         : QStringLiteral("%1 registro(s)").arg(count));
    updateActions();
}

void MainWindow::updateActions()
{
    int inTransit = 0;
    int delivered = 0;
    const QVector<qint64> ids = selectedIds();
    for (const qint64 id : ids) {
        const Freight *freight = m_model->freightById(id);
        if (!freight) {
            continue;
        }
        if (freight->isDelivered()) {
            ++delivered;
        } else {
            ++inTransit;
        }
    }

    m_deliverAction->setEnabled(inTransit > 0);
    m_deliverButton->setEnabled(inTransit > 0);
    m_deliverButton->setText(inTransit > 1 ? QStringLiteral("✓ Dar baixa (%1)").arg(inTransit)
                                           : QStringLiteral("✓ Dar baixa"));
    m_undoDeliveryAction->setEnabled(delivered > 0);

    const bool single = ids.size() == 1;
    m_editAction->setEnabled(single);
    m_editButton->setEnabled(single);
    m_deleteAction->setEnabled(single);
    m_deleteButton->setEnabled(single);
}

void MainWindow::createFreight()
{
    FreightDialog dialog(m_model->distinctOrigins(), m_model->distinctDestinations(), this);
    Freight initial;
    initial.loadingDate = QDate::currentDate();
    dialog.setFreight(initial);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    Freight freight = dialog.freight();
    QString error;
    if (!m_repository.insert(&freight, &error)) {
        showRepositoryError(QStringLiteral("Não foi possível salvar o frete"), error);
        return;
    }

    m_model->addFreight(freight);
    refreshSummary();
    selectFreight(freight.id);
    statusBar()->showMessage(QStringLiteral("Frete criado com sucesso"), 3500);
}

void MainWindow::editSelectedFreight()
{
    const QVector<qint64> ids = selectedIds();
    if (ids.size() == 1) {
        editFreight(ids.first());
    }
}

void MainWindow::editFreight(qint64 id)
{
    const Freight *stored = m_model->freightById(id);
    if (!stored) {
        return;
    }
    const Freight current = *stored;

    FreightDialog dialog(m_model->distinctOrigins(), m_model->distinctDestinations(), this);
    dialog.setFreight(current);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const Freight updated = dialog.freight();
    QString error;
    if (!m_repository.update(updated, &error)) {
        showRepositoryError(QStringLiteral("Não foi possível atualizar o frete"), error);
        return;
    }

    // Atualiza só esta linha na tela.
    m_model->replaceFreight(updated);
    refreshSummary();
    statusBar()->showMessage(QStringLiteral("Frete atualizado com sucesso"), 3500);
}

void MainWindow::deleteSelectedFreight()
{
    const QVector<Freight> selected = selectedFreights();
    if (selected.size() != 1) {
        return;
    }
    const Freight &freight = selected.first();

    const auto answer = QMessageBox::warning(
        this,
        QStringLiteral("Excluir frete"),
        QStringLiteral("Deseja realmente excluir %1?\n\nEssa ação não pode ser desfeita.").arg(freightReference(freight)),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    QString error;
    if (!m_repository.remove(freight.id, &error)) {
        showRepositoryError(QStringLiteral("Não foi possível excluir o frete"), error);
        return;
    }

    m_model->removeFreight(freight.id);
    refreshSummary();
    statusBar()->showMessage(QStringLiteral("Frete excluído"), 3500);
}

void MainWindow::deliverSelected()
{
    QVector<Freight> targets;
    const QVector<Freight> selected = selectedFreights();
    for (const Freight &freight : selected) {
        if (!freight.isDelivered()) {
            targets.append(freight);
        }
    }
    if (targets.isEmpty()) {
        statusBar()->showMessage(QStringLiteral("Selecione um ou mais fretes em trânsito para dar baixa."), 4000);
        return;
    }

    DeliveryDialog dialog(targets, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QVector<qint64> ids;
    ids.reserve(targets.size());
    for (const Freight &freight : std::as_const(targets)) {
        ids.append(freight.id);
    }
    const QDate deliveryDate = dialog.deliveryDate();

    QString error;
    if (!m_repository.setDeliveryStatus(ids, deliveryDate, &error)) {
        showRepositoryError(QStringLiteral("Não foi possível dar baixa"), error);
        return;
    }

    // Só as linhas que mudaram são redesenhadas; a posição da tabela é mantida.
    m_model->setDeliveryStatus(ids, deliveryDate);
    refreshSummary();
    statusBar()->showMessage(ids.size() == 1
                                 ? QStringLiteral("Baixa registrada: entregue em %1").arg(formatDate(deliveryDate))
                                 : QStringLiteral("Baixa registrada em %1 fretes: entregues em %2")
                                       .arg(ids.size())
                                       .arg(formatDate(deliveryDate)),
                             5000);
}

void MainWindow::returnSelectedToTransit()
{
    QVector<qint64> ids;
    const QVector<Freight> selected = selectedFreights();
    for (const Freight &freight : selected) {
        if (freight.isDelivered()) {
            ids.append(freight.id);
        }
    }
    if (ids.isEmpty()) {
        return;
    }

    const auto answer = QMessageBox::question(
        this,
        QStringLiteral("Voltar para em trânsito"),
        QStringLiteral("Voltar %1 frete(s) para \"Em trânsito\"?\n\nA data de entrega será apagada.").arg(ids.size()),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    QString error;
    if (!m_repository.setDeliveryStatus(ids, QDate(), &error)) {
        showRepositoryError(QStringLiteral("Não foi possível desfazer a baixa"), error);
        return;
    }

    m_model->setDeliveryStatus(ids, QDate());
    refreshSummary();
    statusBar()->showMessage(QStringLiteral("%1 frete(s) voltaram para \"Em trânsito\"").arg(ids.size()), 4000);
}

void MainWindow::exportCsv()
{
    const int count = m_proxy->rowCount();
    if (count == 0) {
        QMessageBox::information(this,
                                 QStringLiteral("Nada para exportar"),
                                 QStringLiteral("Não há fretes nos filtros atuais."));
        return;
    }

    const QString suggested = QStringLiteral("fretes_biegai_osnildo_%1.csv")
                                  .arg(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    const QString path = QFileDialog::getSaveFileName(this,
                                                      QStringLiteral("Exportar fretes"),
                                                      suggested,
                                                      QStringLiteral("Arquivo CSV (*.csv)"));
    if (path.isEmpty()) {
        return;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, QStringLiteral("Falha na exportação"), file.errorString());
        return;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << "Data carregamento;CTE;Nota fiscal;Data entrega;Status;Peso (t);Origem;Destino;Placa;Motorista;"
              "Modo receita;Valor informado receita;Receita total;Modo motorista;Valor informado motorista;"
              "Motorista total;Margem;Observações\n";
    const QLocale &locale = brazilLocale();

    // Exporta exatamente o que está na tela, na mesma ordem.
    for (int row = 0; row < count; ++row) {
        const QModelIndex source = m_proxy->mapToSource(m_proxy->index(row, 0));
        const Freight &freight = m_model->freightAt(source.row());
        const QStringList values = {
            formatDate(freight.loadingDate),
            freight.cte,
            freight.invoice,
            formatDate(freight.deliveryDate),
            freight.isDelivered() ? QStringLiteral("Entregue") : QStringLiteral("Em trânsito"),
            locale.toString(freight.weightKg / 1000.0, 'f', 3),
            freight.origin,
            freight.destination,
            freight.plate,
            freight.driver,
            freight.revenueMode == QStringLiteral("POR_TONELADA") ? QStringLiteral("Por tonelada") : QStringLiteral("Valor fechado"),
            locale.toString(freight.revenueInput, 'f', 2),
            locale.toString(freight.revenueTotal(), 'f', 2),
            freight.driverMode == QStringLiteral("POR_TONELADA") ? QStringLiteral("Por tonelada") : QStringLiteral("Valor fechado"),
            locale.toString(freight.driverInput, 'f', 2),
            locale.toString(freight.driverTotal(), 'f', 2),
            locale.toString(freight.margin(), 'f', 2),
            freight.notes
        };
        QStringList escaped;
        escaped.reserve(values.size());
        for (const QString &value : values) {
            escaped.append(csvCell(value));
        }
        stream << escaped.join(QLatin1Char(';')) << '\n';
    }

    if (!file.commit()) {
        QMessageBox::critical(this, QStringLiteral("Falha na exportação"), file.errorString());
        return;
    }
    statusBar()->showMessage(QStringLiteral("CSV exportado com sucesso"), 4000);
}

void MainWindow::showContextMenu(const QPoint &position)
{
    // Clique direito numa linha não selecionada: seleciona só ela.
    const QModelIndex index = m_table->indexAt(position);
    if (index.isValid() && !m_table->selectionModel()->isRowSelected(index.row(), QModelIndex())) {
        m_table->selectionModel()->setCurrentIndex(
            index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
    updateActions();

    QMenu menu(this);
    menu.addAction(m_deliverAction);
    menu.addAction(m_undoDeliveryAction);
    menu.addSeparator();
    menu.addAction(m_editAction);
    menu.addAction(m_deleteAction);
    menu.exec(m_table->viewport()->mapToGlobal(position));
}

void MainWindow::focusFirstResult()
{
    if (m_proxy->rowCount() == 0) {
        return;
    }
    const QModelIndex first = m_proxy->index(0, 0);
    m_table->selectionModel()->setCurrentIndex(
        first, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    m_table->scrollTo(first);
    m_table->setFocus();
}

void MainWindow::selectFreight(qint64 id)
{
    const int sourceRow = m_model->rowForId(id);
    if (sourceRow < 0) {
        return;
    }
    const QModelIndex index = m_proxy->mapFromSource(m_model->index(sourceRow, 0));
    if (!index.isValid()) {
        return; // fora do filtro atual
    }
    m_table->selectionModel()->setCurrentIndex(
        index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    m_table->scrollTo(index);
}

QVector<qint64> MainWindow::selectedIds() const
{
    QModelIndexList rows = m_table->selectionModel()->selectedRows(Col::LoadingDateColumn);
    // Na ordem em que aparecem na tela.
    std::sort(rows.begin(), rows.end(), [](const QModelIndex &left, const QModelIndex &right) {
        return left.row() < right.row();
    });

    QVector<qint64> ids;
    ids.reserve(rows.size());
    for (const QModelIndex &index : std::as_const(rows)) {
        ids.append(index.data(FreightTableModel::IdRole).toLongLong());
    }
    return ids;
}

QVector<Freight> MainWindow::selectedFreights() const
{
    QVector<Freight> freights;
    const QVector<qint64> ids = selectedIds();
    freights.reserve(ids.size());
    for (const qint64 id : ids) {
        if (const Freight *freight = m_model->freightById(id)) {
            freights.append(*freight);
        }
    }
    return freights;
}

QString MainWindow::csvCell(const QString &value) const
{
    QString escaped = value;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QStringLiteral("\"") + escaped + QStringLiteral("\"");
}

void MainWindow::showRepositoryError(const QString &title, const QString &details)
{
    QMessageBox::critical(this, title, details);
}
