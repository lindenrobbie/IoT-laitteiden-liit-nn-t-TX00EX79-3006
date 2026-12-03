#pragma once

// The applied alarm thresholds. The one place they are validated and set.
class DeviceState
{
public:
    DeviceState(float low, float high);

    // true = applied, false = rejected (state unchanged)
    bool apply(float low, float high);

    float low() const  { return low_; }
    float high() const { return high_; }

private:
    float low_;
    float high_;
};
