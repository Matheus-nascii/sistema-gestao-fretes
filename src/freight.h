#pragma once

#include "calculations.h"

#include <QDate>
#include <QString>

struct Freight {
    qint64 id = 0;
    int sourceRow = 0;
    QDate loadingDate;
    QString cte;
    QString invoice;
    QDate deliveryDate;
    QString status = QStringLiteral("EM_TRANSITO");
    double weightKg = 0.0;
    QString origin;
    QString destination;
    QString plate;
    QString driver;
    QString revenueMode = QStringLiteral("POR_TONELADA");
    double revenueInput = 0.0;
    QString driverMode = QStringLiteral("POR_TONELADA");
    double driverInput = 0.0;
    QString notes;

    static PricingMode pricingMode(const QString &databaseValue)
    {
        return databaseValue == QStringLiteral("VALOR_FECHADO")
            ? PricingMode::Fixed
            : PricingMode::PerTon;
    }

    double revenueTotal() const
    {
        return calculateTotal(weightKg, revenueInput, pricingMode(revenueMode));
    }

    double driverTotal() const
    {
        return calculateTotal(weightKg, driverInput, pricingMode(driverMode));
    }

    double margin() const
    {
        return roundMoney(revenueTotal() - driverTotal());
    }

    bool isDelivered() const
    {
        return status == QStringLiteral("ENTREGUE");
    }
};
