#pragma once

#include <tlor/registry.hpp>

namespace tlor {

void register_builtin_methods(Registry& registry);

Plan schedule_threshold(const ScheduleRequest& request);
MethodInfo threshold_info();

Plan schedule_frequency(const ScheduleRequest& request);
MethodInfo frequency_info();

Plan schedule_week_policy(const ScheduleRequest& request);
MethodInfo week_policy_info();

Plan schedule_week_policy2(const ScheduleRequest& request);
MethodInfo week_policy2_info();

Plan schedule_week_policy3(const ScheduleRequest& request);
MethodInfo week_policy3_info();

DayRoutes route_nearest_neighbour(const RouteRequest& request);
MethodInfo nearest_neighbour_info();

DayRoutes route_greedy(const RouteRequest& request);
MethodInfo greedy_info();

Solution improve_shift_day(const ImproveRequest& request);
MethodInfo shift_day_info();

Solution improve_insert_nearby(const ImproveRequest& request);
MethodInfo insert_nearby_info();

}
