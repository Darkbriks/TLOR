#include "methods/methods.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace tlor {

namespace {

double finite_or(const std::vector<double>* values, Node node, double fallback) {
    if (values == nullptr) {
        return fallback;
    }
    const double v = (*values)[static_cast<std::size_t>(node)];
    return std::isfinite(v) ? v : fallback;
}

struct PointPlan {
    Node point = 0;
    double mean_kg = 0;
    std::vector<std::vector<std::int32_t>> candidates;
};

class Frequency {
public:
    explicit Frequency(const ScheduleRequest& request)
        : r_(request), period_(request.horizon), days_(request.repeat_until - request.start_day + 1) {
        for (std::int32_t k = 0; k < period_; ++k) {
            const bool works = r_.fleet.available_count(r_.start_day + k) > 0;
            working_.push_back(works);
            if (works) {
                work_days_.push_back(k);
            }
        }
    }

    Plan run() {
        std::vector<PointPlan> points;
        {
            Phase phase(r_.report, "gaps");
            const double default_threshold = r_.params.get_double("threshold");
            const std::vector<double>* thresholds =
                r_.params.get_bool("use_point_threshold") ? r_.instance.attribute("threshold") : nullptr;
            const std::vector<double>* max_days = r_.instance.attribute("max_days");
            std::int64_t unservable = 0;
            for (Node point : r_.instance.active_points()) {
                const double limit = finite_or(thresholds, point, default_threshold) * r_.instance.capacity(point);
                std::int32_t gap = longest_gap(point, limit);
                const double cap = finite_or(max_days, point, 0.0);
                if (cap > 0) {
                    gap = std::min(gap, static_cast<std::int32_t>(std::floor(cap)));
                }
                PointPlan p{point, mean_kg(point), candidates(gap, first_due(point, limit, cap))};
                if (p.candidates.empty()) {
                    p.candidates.push_back(work_days_);
                    ++unservable;
                }
                points.push_back(std::move(p));
            }
            count(r_.report, "unservable_points", unservable);
        }
        Phase phase(r_.report, "assign");
        std::ranges::stable_sort(points, std::ranges::greater{}, &PointPlan::mean_kg);
        Plan plan(r_.start_day, period_);
        std::vector<double> load(static_cast<std::size_t>(period_), 0.0);
        std::int64_t collections = 0;
        for (const PointPlan& p : points) {
            const std::vector<std::int32_t>& visits = best(p, load);
            const std::vector<double> added = expected(visits, p.mean_kg);
            for (std::size_t j = 0; j < visits.size(); ++j) {
                load[static_cast<std::size_t>(visits[j])] += added[j];
                plan.add(r_.start_day + visits[j], p.point);
            }
            collections += static_cast<std::int64_t>(visits.size());
        }
        count(r_.report, "collections", collections);
        return plan;
    }

private:
    std::int32_t longest_gap(Node point, double limit) const {
        std::vector<double> window(static_cast<std::size_t>(days_), 0.0);
        std::int32_t gap = 0;
        for (std::int32_t g = 1; g <= days_; ++g) {
            double worst = 0;
            for (std::int32_t i = 0; i + g <= days_; ++i) {
                double& sum = window[static_cast<std::size_t>(i)];
                sum += r_.instance.demand().at(r_.start_day + i + g - 1, point);
                worst = std::max(worst, sum);
            }
            if (worst > limit) {
                break;
            }
            gap = g;
        }
        return gap;
    }

    double mean_kg(Node point) const {
        double total = 0;
        for (std::int32_t i = 0; i < days_; ++i) {
            total += r_.instance.demand().at(r_.start_day + i, point);
        }
        return total / static_cast<double>(days_);
    }

    std::int32_t first_due(Node point, double limit, double max_days) const {
        const auto at = static_cast<std::size_t>(point);
        std::int32_t due = period_ - 1;
        if (max_days > 0) {
            const Day last = r_.start_state.last_collection[at];
            due = std::min(due, static_cast<std::int32_t>(std::floor(max_days)) + last - r_.start_day);
        }
        double level = r_.start_state.level_kg[at];
        for (std::int32_t k = 0; k <= due; ++k) {
            level += r_.instance.demand().at(r_.start_day + k, point);
            if (level > limit) {
                return k - 1;
            }
        }
        return due;
    }

    std::vector<std::vector<std::int32_t>> candidates(std::int32_t gap, std::int32_t due) const {
        std::vector<std::vector<std::int32_t>> sets = visit_sets(gap);
        if (sets.empty()) {
            return sets;
        }
        const auto first = [](const std::vector<std::int32_t>& visits) { return visits.front(); };
        const std::int32_t earliest = first(std::ranges::min(sets, {}, first));
        const std::int32_t latest_first = std::max(due, earliest);
        std::erase_if(sets, [&](const auto& visits) { return first(visits) > latest_first; });
        const std::size_t fewest = std::ranges::min(sets, {}, &std::vector<std::int32_t>::size).size();
        std::erase_if(sets, [fewest](const auto& visits) { return visits.size() > fewest; });
        return sets;
    }

    std::vector<std::vector<std::int32_t>> visit_sets(std::int32_t gap) const {
        std::vector<std::vector<std::int32_t>> sets;
        for (std::int32_t offset : work_days_) {
            std::vector<std::int32_t> visits{offset};
            std::int32_t at = offset;
            bool feasible = true;
            while (feasible && at + gap < offset + period_) {
                std::int32_t next = at + gap;
                while (next > at && !working_[static_cast<std::size_t>(next % period_)]) {
                    --next;
                }
                feasible = next > at;
                at = next;
                visits.push_back(next % period_);
            }
            if (feasible) {
                std::ranges::sort(visits);
                sets.push_back(std::move(visits));
            }
        }
        return sets;
    }

    std::vector<double> expected(const std::vector<std::int32_t>& visits, double mean) const {
        std::vector<double> added;
        for (std::size_t j = 0; j < visits.size(); ++j) {
            const std::int32_t previous = j == 0 ? visits.back() - period_ : visits[j - 1];
            added.push_back(mean * static_cast<double>(visits[j] - previous));
        }
        return added;
    }

    const std::vector<std::int32_t>& best(const PointPlan& p, const std::vector<double>& load) const {
        const std::vector<std::int32_t>* chosen = nullptr;
        double best_max = 0;
        double best_sum = 0;
        for (const auto& visits : p.candidates) {
            const std::vector<double> added = expected(visits, p.mean_kg);
            double heaviest = 0;
            double sum = 0;
            for (std::size_t j = 0; j < visits.size(); ++j) {
                const double after = load[static_cast<std::size_t>(visits[j])] + added[j];
                heaviest = std::max(heaviest, after);
                sum += after;
            }
            if (chosen == nullptr || heaviest < best_max || (heaviest == best_max && sum < best_sum)) {
                chosen = &visits;
                best_max = heaviest;
                best_sum = sum;
            }
        }
        return *chosen;
    }

    const ScheduleRequest& r_;
    std::int32_t period_;
    std::int32_t days_;
    std::vector<bool> working_;
    std::vector<std::int32_t> work_days_;
};

}

Plan schedule_frequency(const ScheduleRequest& request) { return Frequency(request).run(); }

MethodInfo frequency_info() {
    return MethodInfo{
        "frequency",
        "Visit each point at a fixed frequency in a repeated pattern, sized on its worst demand window",
        {
            {"threshold", ParamType::real, 0.85, 1e-9, 1.0, "Fill rate a point must not exceed, from 0 to 1"},
            {"use_point_threshold", ParamType::boolean, true, std::nullopt, std::nullopt,
             "Use the per-point 'threshold' attribute when it is set"},
        },
        true,
    };
}

}
