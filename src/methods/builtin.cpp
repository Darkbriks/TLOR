#include "methods/methods.hpp"

namespace tlor {

void register_builtin_methods(Registry& registry) {
    registry.add_schedule(threshold_info(), schedule_threshold);
    registry.add_schedule(frequency_info(), schedule_frequency);
    registry.add_schedule(weekly_proximity_info(), schedule_weekly_proximity);
    registry.add_schedule(weekly_balanced_info(), schedule_weekly_balanced);
    registry.add_schedule(weekly_clustered_info(), schedule_weekly_clustered);
    registry.add_route(nearest_neighbour_info(), route_nearest_neighbour);
    registry.add_route(greedy_info(), route_greedy);
    registry.add_route(clarke_wright_info(), route_clarke_wright);
    registry.add_improve(shift_day_info(), improve_shift_day);
    registry.add_improve(insert_nearby_info(), improve_insert_nearby);
}

}
