#pragma once

#include <cmath>

enum class PricingMode {
    PerTon,
    Fixed
};

inline double roundMoney(double value)
{
    return std::round(value * 100.0) / 100.0;
}

inline double calculateTotal(double weightKg, double inputValue, PricingMode mode)
{
    const double rawValue = mode == PricingMode::PerTon
        ? (weightKg / 1000.0) * inputValue
        : inputValue;
    return roundMoney(rawValue);
}

inline double calculateMargin(double weightKg,
                              double revenueInput,
                              PricingMode revenueMode,
                              double driverInput,
                              PricingMode driverMode)
{
    return roundMoney(calculateTotal(weightKg, revenueInput, revenueMode)
                      - calculateTotal(weightKg, driverInput, driverMode));
}
