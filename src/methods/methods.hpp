#pragma once

#include <tlor/registry.hpp>

namespace tlor {

void register_builtin_methods(Registry& registry);

Plan schedule_threshold(const ScheduleRequest& request);
MethodInfo threshold_info();

Plan schedule_frequency(const ScheduleRequest& request);
MethodInfo frequency_info();

Plan schedule_weekly_proximity(const ScheduleRequest& request);
MethodInfo weekly_proximity_info();

Plan schedule_weekly_balanced(const ScheduleRequest& request);
MethodInfo weekly_balanced_info();

Plan schedule_weekly_clustered(const ScheduleRequest& request);
MethodInfo weekly_clustered_info();

DayRoutes route_nearest_neighbour(const RouteRequest& request);
MethodInfo nearest_neighbour_info();

DayRoutes route_greedy(const RouteRequest& request);
MethodInfo greedy_info();

DayRoutes route_clarke_wright(const RouteRequest& request);
MethodInfo clarke_wright_info();

Solution improve_shift_day(const ImproveRequest& request);
MethodInfo shift_day_info();

Solution improve_insert_nearby(const ImproveRequest& request);
MethodInfo insert_nearby_info();

}
