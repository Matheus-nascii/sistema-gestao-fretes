#pragma once

#include "freight.h"

#include <QDialog>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;

class FreightDialog : public QDialog {
public:
    // As listas de origem/destino (autocompletar) vêm da memória, sem consultar o banco.
    FreightDialog(const QStringList &origins, const QStringList &destinations, QWidget *parent = nullptr);

    void setFreight(const Freight &freight);
    Freight freight() const;

protected:
    void accept() override;

private:
    void buildInterface(const QStringList &origins, const QStringList &destinations);
    void updateDeliveryState();
    void updatePricingLabels();
    void updatePreview();
    QString money(double value) const;

    Freight m_freight;
    QDateEdit *m_loadingDate = nullptr;
    QLineEdit *m_cte = nullptr;
    QLineEdit *m_invoice = nullptr;
    QCheckBox *m_delivered = nullptr;
    QDateEdit *m_deliveryDate = nullptr;
    QDoubleSpinBox *m_weightTons = nullptr;
    QLineEdit *m_origin = nullptr;
    QLineEdit *m_destination = nullptr;
    QLineEdit *m_plate = nullptr;
    QLineEdit *m_driver = nullptr;
    QComboBox *m_revenueMode = nullptr;
    QDoubleSpinBox *m_revenueInput = nullptr;
    QLabel *m_revenueInputLabel = nullptr;
    QComboBox *m_driverMode = nullptr;
    QDoubleSpinBox *m_driverInput = nullptr;
    QLabel *m_driverInputLabel = nullptr;
    QLabel *m_revenuePreview = nullptr;
    QLabel *m_driverPreview = nullptr;
    QLabel *m_marginPreview = nullptr;
    QPlainTextEdit *m_notes = nullptr;
};
