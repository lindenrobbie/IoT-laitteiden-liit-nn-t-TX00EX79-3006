#include "device_state.hpp"
#include "config.hpp"

DeviceState::DeviceState(float low, float high)
{
    low_ = low;
    high_ = high;
}

bool DeviceState::apply(float low, float high)
{
    bool lowInRange = low >= TEMP_MIN_C;
    bool highInRange = high <= TEMP_MAX_C;
    bool lowBelowHigh = low < high;
    bool valid = lowInRange && highInRange && lowBelowHigh;
    if (!valid)
    {
        return false;
    }
    low_ = low;
    high_ = high;
    return true;
}
