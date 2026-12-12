/**
 * @file state.hpp
 * @brief Content of every container at the start of a day.
 */
#pragma once

#include <tlor/instance.hpp>
#include <tlor/types.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

namespace tlor {

/** @brief Instance attribute holding the estimated level of each point at the start, in kilograms. */
inline constexpr std::string_view initial_level_attribute = "initial_level_kg";

/** @brief Waste in each container at the start of a day, and the last day each was collected. */
struct State {
    /** @brief Waste in kilograms, per node. */
    std::vector<double> level_kg;
    /** @brief Last collection day, per node; -1 when never collected. */
    std::vector<Day> last_collection;

    /** @brief Empty containers, never collected. */
    static State initial(std::int32_t node_count);

    /**
     * @brief Points filled from the instance's initial_level_kg attribute, never collected.
     *
     * A node without the attribute, or with a NaN value, or that is not a point, starts empty.
     */
    static State initial(const Instance& instance);

    /**
     * @brief Every point filled to fill_rate times its capacity, the other nodes empty, never collected.
     *
     * Throws Status::invalid_argument unless fill_rate is in [0, 1].
     */
    static State filled(const Instance& instance, double fill_rate);
};

/**
 * @brief Throws Status::invalid_argument unless the state has node_count entries, finite non-negative levels and
 * last collections in [-1, start_day).
 */
void validate_state(const State& state, std::int32_t node_count, Day start_day);

}
