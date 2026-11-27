#pragma once

#include "freightrepository.h"

#include <QMainWindow>
#include <QVector>

class QAction;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPoint;
class QPushButton;
class QTableView;
class QTimer;
class FreightFilterProxy;
class FreightTableModel;

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(const QSqlDatabase &database, QWidget *parent = nullptr);

private:
    void buildInterface();
    void createActions();
    void loadStyleSheet();
    void configureColumns();

    void reloadFromDatabase();
    void applyFilters();
    void refreshSummary();
    void updateActions();

    void createFreight();
    void editSelectedFreight();
    void editFreight(qint64 id);
    void deleteSelectedFreight();
    void deliverSelected();
    void returnSelectedToTransit();
    void exportCsv();

    void showContextMenu(const QPoint &position);
    void focusFirstResult();
    void selectFreight(qint64 id);
    QVector<qint64> selectedIds() const;
    QVector<Freight> selectedFreights() const;
    QString csvCell(const QString &value) const;
    void showRepositoryError(const QString &title, const QString &details);

    FreightRepository m_repository;
    FreightTableModel *m_model = nullptr;
    FreightFilterProxy *m_proxy = nullptr;

    QLineEdit *m_search = nullptr;
    QComboBox *m_status = nullptr;
    QCheckBox *m_periodEnabled = nullptr;
    QDateEdit *m_dateFrom = nullptr;
    QDateEdit *m_dateTo = nullptr;
    QPushButton *m_deliverButton = nullptr;
    QPushButton *m_editButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QTableView *m_table = nullptr;
    QLabel *m_totalKpi = nullptr;
    QLabel *m_transitKpi = nullptr;
    QLabel *m_revenueKpi = nullptr;
    QLabel *m_driverKpi = nullptr;
    QLabel *m_marginKpi = nullptr;
    QLabel *m_resultCount = nullptr;
    QTimer *m_searchTimer = nullptr;

    QAction *m_deliverAction = nullptr;
    QAction *m_undoDeliveryAction = nullptr;
    QAction *m_editAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QAction *m_newAction = nullptr;
    QAction *m_findAction = nullptr;
    QAction *m_reloadAction = nullptr;
};
