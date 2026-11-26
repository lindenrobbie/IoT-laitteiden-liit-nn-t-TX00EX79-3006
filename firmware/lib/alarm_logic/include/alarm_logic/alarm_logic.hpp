#pragma once

namespace alarm_logic 
{
enum class Status { Low, Normal, High };

Status evaluate(float temperatureC, float lowC, float highC);

const char* to_string(Status status);

}  
// namespace alarm_logic
