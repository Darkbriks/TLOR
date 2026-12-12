#include <tlor/final_fill.hpp>

#include <tlor/error.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace tlor {

namespace {

constexpr double unbounded = std::numeric_limits<double>::infinity();

double rate(const Params& params, std::string_view name, double fallback) {
    if (!params.contains(name)) {
        return fallback;
    }
    const Value& value = *params.find(name);
    if (std::holds_alternative<bool>(value)) {
        throw Error(Status::invalid_param, "final fill parameter '" + std::string(name) + "' must be a number");
    }
    const double v = params.get_double(name);
    if (!std::isfinite(v) || v < 0) {
        throw Error(Status::invalid_param,
                    "final fill parameter '" + std::string(name) + "' must be a finite non-negative number");
    }
    return v;
}

bool flag(const Params& params, std::string_view name, bool fallback) {
    return params.contains(name) ? params.get_bool(name) : fallback;
}

}

FinalFill FinalFill::from_params(const Params& params) {
    for (const auto& [name, value] : params.values()) {
        if (name != "enabled" && name != "max_total_ratio" && name != "max_fill" && name != "below_threshold") {
            throw Error(Status::invalid_param, "unknown final fill parameter '" + name + "'");
        }
    }
    const FinalFill defaults;
    return FinalFill{
        flag(params, "enabled", defaults.enabled),
        rate(params, "max_total_ratio", defaults.max_total_ratio),
        rate(params, "max_fill", defaults.max_fill),
        flag(params, "below_threshold", defaults.below_threshold),
    };
}

Params FinalFill::to_params() const {
    Params p;
    p.set("enabled", enabled);
    p.set("max_total_ratio", max_total_ratio);
    p.set("max_fill", max_fill);
    p.set("below_threshold", below_threshold);
    return p;
}

double FinalFill::point_limit_kg(const Instance& instance, Node point) const {
    if (!enabled) {
        return unbounded;
    }
    double limit = max_fill;
    if (below_threshold) {
        if (const std::vector<double>* thresholds = instance.attribute("threshold")) {
            const double threshold = (*thresholds)[static_cast<std::size_t>(point)];
            if (std::isfinite(threshold)) {
                limit = std::min(limit, threshold);
            }
        }
    }
    return limit * instance.capacity(point);
}

double FinalFill::total_limit_kg(const Instance& instance, const State& start) const {
    if (!enabled) {
        return unbounded;
    }
    double total = 0;
    for (Node point : instance.active_points()) {
        total += start.level_kg[static_cast<std::size_t>(point)];
    }
    return max_total_ratio * total;
}

}
