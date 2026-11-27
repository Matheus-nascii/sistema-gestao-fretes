#include "calculations.h"

#include <cassert>
#include <cmath>
#include <iostream>

namespace {

bool closeEnough(double actual, double expected)
{
    return std::abs(actual - expected) < 0.001;
}

} // namespace

int main()
{
    assert(closeEnough(calculateTotal(38400.0, 330.0, PricingMode::PerTon), 12672.0));
    assert(closeEnough(calculateTotal(38400.0, 270.0, PricingMode::PerTon), 10368.0));
    assert(closeEnough(calculateTotal(38616.0, 9920.0, PricingMode::Fixed), 9920.0));
    assert(closeEnough(calculateMargin(38400.0,
                                       330.0,
                                       PricingMode::PerTon,
                                       270.0,
                                       PricingMode::PerTon),
                       2304.0));
    assert(closeEnough(calculateMargin(36160.0,
                                       613.0,
                                       PricingMode::PerTon,
                                       14500.0,
                                       PricingMode::Fixed),
                       7666.08));

    std::cout << "Todos os testes de calculo passaram.\n";
    return 0;
}
