#include "billing_engine.h"

#include <cmath>
#include <stdexcept>

namespace evse {

BillingDelta BillingEngine::calculate(const BillingInput &input) const {
    if (!std::isfinite(input.elapsedSeconds) ||
        input.elapsedSeconds < 0.0) {
        throw std::invalid_argument("elapsed seconds must be finite and non-negative");
    }

    if (!std::isfinite(input.voltageVolts) ||
        input.voltageVolts < 0.0) {
        throw std::invalid_argument("voltage must be finite and non-negative");
    }

    if (!std::isfinite(input.currentAmps) ||
        input.currentAmps < 0.0) {
        throw std::invalid_argument("current must be finite and non-negative");
    }

    if (input.energyPriceCentsPerKwh < 0) {
        throw std::invalid_argument("energy price must be non-negative");
    }

    if (input.servicePriceCentsPerKwh < 0) {
        throw std::invalid_argument("service price must be non-negative");
    }

    const double powerKw =
        input.voltageVolts * input.currentAmps / 1000.0;

    const double energyKwh =
        powerKw * input.elapsedSeconds / 3600.0;

    const std::int64_t totalPriceCentsPerKwh =
        input.energyPriceCentsPerKwh +
        input.servicePriceCentsPerKwh;

    const double costCents =
        energyKwh * static_cast<double>(totalPriceCentsPerKwh);

    return {powerKw, energyKwh, costCents};
}

}