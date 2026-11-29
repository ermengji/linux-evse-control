#include "billing_engine.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {

bool nearlyEqual(double actual,
                 double expected,
                 double tolerance = 1e-9) {
    return std::abs(actual - expected) <= tolerance;
}

void expectInvalidArgument(const evse::BillingInput &input) {
    evse::BillingEngine engine;
    bool exceptionThrown = false;

    try {
        engine.calculate(input);
    } catch (const std::invalid_argument &) {
        exceptionThrown = true;
    }

    assert(exceptionThrown);
}

void testOneHourBilling() {
    evse::BillingEngine engine;

    evse::BillingInput input{
        3600.0,
        220.0,
        32.0,
        80,
        20
    };

    const evse::BillingDelta result = engine.calculate(input);

    assert(nearlyEqual(result.powerKw, 7.04));
    assert(nearlyEqual(result.energyKwh, 7.04));
    assert(nearlyEqual(result.costCents, 704.0));
}

void testTenSecondBilling() {
    evse::BillingEngine engine;

    evse::BillingInput input{
        10.0,
        220.0,
        32.0,
        80,
        20
    };

    const evse::BillingDelta result = engine.calculate(input);

    assert(nearlyEqual(result.powerKw, 7.04));
    assert(nearlyEqual(result.energyKwh, 7.04 * 10.0 / 3600.0));
    assert(nearlyEqual(
        result.costCents,
        7.04 * 10.0 / 3600.0 * 100.0
    ));
}

void testZeroDuration() {
    evse::BillingEngine engine;

    evse::BillingInput input{
        0.0,
        220.0,
        32.0,
        80,
        20
    };

    const evse::BillingDelta result = engine.calculate(input);

    assert(nearlyEqual(result.powerKw, 7.04));
    assert(nearlyEqual(result.energyKwh, 0.0));
    assert(nearlyEqual(result.costCents, 0.0));
}

void testInvalidInputs() {
    evse::BillingInput input{
        1.0,
        220.0,
        32.0,
        80,
        20
    };

    input.elapsedSeconds = -1.0;
    expectInvalidArgument(input);

    input = {1.0, -220.0, 32.0, 80, 20};
    expectInvalidArgument(input);

    input = {1.0, 220.0, -32.0, 80, 20};
    expectInvalidArgument(input);

    input = {1.0, 220.0, 32.0, -1, 20};
    expectInvalidArgument(input);

    input = {1.0, 220.0, 32.0, 80, -1};
    expectInvalidArgument(input);

    input = {
        std::numeric_limits<double>::quiet_NaN(),
        220.0,
        32.0,
        80,
        20
    };
    expectInvalidArgument(input);

    input = {
        1.0,
        std::numeric_limits<double>::infinity(),
        32.0,
        80,
        20
    };
    expectInvalidArgument(input);
}

}

int main() {
    testOneHourBilling();
    testTenSecondBilling();
    testZeroDuration();
    testInvalidInputs();

    std::cout << "All billing engine tests passed\n";
    return 0;
}