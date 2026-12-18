#pragma once

#include "methods/methods.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace tlor {

using WeeklyPolicy = std::vector<std::vector<bool>>;

struct WeeklyProblem {
    std::vector<Node> points;
    std::vector<int> dur_max;
    std::int32_t working_days;
};

using WeeklySolver = std::function<std::optional<WeeklyPolicy>(const WeeklyProblem&)>;

Plan schedule_weekly(const ScheduleRequest& request, std::string_view method, const WeeklySolver& solve);

std::vector<ParamSpec> weekly_params();

}
