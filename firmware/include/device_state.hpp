#pragma once

// applied alarm limits, only apply() changes them
class DeviceState
{
public:
    DeviceState(float low, float high);

    // false = rejected, nothing changes
    bool apply(float low, float high);

    float low() const  { return low_; }
    float high() const { return high_; }

private:
    float low_;
    float high_;
};
