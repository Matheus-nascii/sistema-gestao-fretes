#pragma once

#include "freight.h"

#include <QDate>
#include <QDialog>
#include <QVector>

class QDateEdit;

// Janela pequena de baixa: mostra os fretes escolhidos e pede só a data de entrega.
class DeliveryDialog : public QDialog {
public:
    explicit DeliveryDialog(const QVector<Freight> &freights, QWidget *parent = nullptr);

    QDate deliveryDate() const;

protected:
    void accept() override;

private:
    QDate m_latestLoadingDate;
    QDateEdit *m_date = nullptr;
};
