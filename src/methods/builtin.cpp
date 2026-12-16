#include "methods/methods.hpp"

namespace tlor {

void register_builtin_methods(Registry& registry) {
    registry.add_schedule(threshold_info(), schedule_threshold);
    registry.add_schedule(frequency_info(), schedule_frequency);
    registry.add_schedule(week_policy_info(), schedule_week_policy);
    registry.add_schedule(week_policy2_info(), schedule_week_policy2);
    registry.add_schedule(week_policy3_info(), schedule_week_policy3);
    registry.add_route(nearest_neighbour_info(), route_nearest_neighbour);
    registry.add_route(greedy_info(), route_greedy);
    registry.add_improve(shift_day_info(), improve_shift_day);
    registry.add_improve(insert_nearby_info(), improve_insert_nearby);
}

}
