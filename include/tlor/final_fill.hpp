/**
 * @file final_fill.hpp
 * @brief Bounds on the waste left in the containers after the last day of a run.
 */
#pragma once

#include <tlor/instance.hpp>
#include <tlor/params.hpp>
#include <tlor/state.hpp>
#include <tlor/types.hpp>

namespace tlor {

/**
 * @brief How full the containers may be left after the last day, so that a run cannot leave its work for later.
 *
 * Read from final fill parameters with the same names; the defaults ask for no more waste at the end than at the
 * start, and no point above its threshold or its capacity.
 */
struct FinalFill {
    /** @brief Whether any bound applies. */
    bool enabled = true;
    /** @brief Largest total mass left in the points, as a multiple of their total mass at the start. */
    double max_total_ratio = 1.0;
    /** @brief Largest fill rate a point may be left with. */
    double max_fill = 1.0;
    /** @brief Whether a point must also be left at or below its "threshold" attribute, when set. */
    bool below_threshold = true;

    /**
     * @brief Reads enabled, max_total_ratio, max_fill and below_threshold, missing ones keeping their default.
     *
     * Throws Status::invalid_param on any other name, a wrong type, or a rate that is not finite and non-negative.
     */
    static FinalFill from_params(const Params& params);

    /** @brief The four parameters, as from_params reads them. */
    [[nodiscard]] Params to_params() const;

    /** @brief Largest level a point may be left with, in kilograms; infinite when no bound applies. */
    [[nodiscard]] double point_limit_kg(const Instance& instance, Node point) const;

    /** @brief Largest total mass the points may be left with, in kilograms; infinite when no bound applies. */
    [[nodiscard]] double total_limit_kg(const Instance& instance, const State& start) const;
};

}
