#include "device_state.hpp"
#include "config.hpp"

DeviceState::DeviceState(float low, float high)
    : low_(low), high_(high) {}

bool DeviceState::apply(float low, float high)
{
    bool inRange = low >= TEMP_MIN_C && high <= TEMP_MAX_C;
    if (!inRange || !(low < high))
    {
        return false;
    }
    low_ = low;
    high_ = high;
    return true;
}
