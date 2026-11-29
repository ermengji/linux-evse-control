#pragma once

#include <cstdint>

namespace evse {

struct BillingInput {
    double elapsedSeconds{0.0};
    double voltageVolts{0.0};
    double currentAmps{0.0};
    std::int64_t energyPriceCentsPerKwh{0};
    std::int64_t servicePriceCentsPerKwh{0};
};

struct BillingDelta {
    double powerKw{0.0};
    double energyKwh{0.0};
    double costCents{0.0};
};

class BillingEngine {
public:
    BillingDelta calculate(const BillingInput &input) const;
};

}