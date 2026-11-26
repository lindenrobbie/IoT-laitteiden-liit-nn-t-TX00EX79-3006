#include <alarm_logic/alarm_logic.hpp>

namespace alarm_logic 
{
Status evaluate(float temperatureC, float lowC, float highC) {
    // TODO: Return Low when temperature <= low threshold.
    if (temperatureC <= lowC)
    {
        return Status::Low;
    }
    // TODO: Return High when temperature >= high threshold.
    if (temperatureC >= highC)
    {
        return Status::High;
    }
    // TODO: Return Normal otherwise.
    return Status::Normal; // temporary placeholder: replace this implementation
}

const char* to_string(Status status) 
{
    // TODO: Map each Status value to a printable status label.
    switch (status)
    {
        case Status::Low:
            return "LOW";        
        
        case Status::Normal:
            return "NORMAL";

        case Status::High:
            return "HIGH";
    }
    return "UNKNOWN";
}
} // namespace alarm_logic
