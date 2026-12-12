#include "pipeline/common.hpp"

#include <tlor/simulate.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

namespace tlor::detail {

namespace {

class Closing {
public:
    Closing(const Instance& instance, const Fleet& fleet, const State& start, Plan& plan, const FinalFill& final_fill)
        : instance_(instance), start_(start), plan_(plan), final_fill_(final_fill),
          last_(static_cast<std::size_t>(instance.node_count()), plan.start() - 1) {
        const SimulationResult sim = simulate(instance, start, plan.start(), plan.horizon(), plan, instance.demand());
        end_ = sim.end.level_kg;
        for (Day day = plan.start(); day < plan.end(); ++day) {
            double room = 0;
            for (TruckId truck : fleet.available_trucks(day)) {
                room += fleet.truck(truck).capacity_kg;
            }
            for (Node point : plan.points(day)) {
                if (instance.is_point(point)) {
                    room -= sim.level(day, point);
                    last_[static_cast<std::size_t>(point)] = day;
                }
            }
            room_.push_back(room);
            if (fleet.available_count(day) > 0) {
                working_.push_back(day);
            }
        }
        std::ranges::reverse(working_);
    }

    std::vector<Day> run(double total_limit_kg) {
        for (Node point : instance_.active_points()) {
            bring_under_limit(point);
        }
        bring_total_under(total_limit_kg);
        return {changed_.begin(), changed_.end()};
    }

    [[nodiscard]] std::int64_t added() const noexcept { return added_; }

private:
    void bring_under_limit(Node point) {
        const double limit = final_fill_.point_limit_kg(instance_, point);
        if (end_[static_cast<std::size_t>(point)] <= limit) {
            return;
        }
        std::optional<Day> latest;
        for (Day day : working_) {
            if (day <= last(point) || left_after(point, day) > limit) {
                break;
            }
            if (fits(point, day)) {
                collect(point, day);
                return;
            }
            latest = latest.value_or(day);
        }
        if (latest) {
            collect(point, *latest);
        }
    }

    void bring_total_under(double limit) {
        for (Day day : working_) {
            while (total() > limit) {
                std::optional<Node> best;
                double best_gain = 0;
                for (Node point : instance_.active_points()) {
                    if (day <= last(point) || !fits(point, day)) {
                        continue;
                    }
                    const double gain = end_[static_cast<std::size_t>(point)] - left_after(point, day);
                    if (gain > best_gain) {
                        best = point;
                        best_gain = gain;
                    }
                }
                if (!best) {
                    break;
                }
                collect(*best, day);
            }
        }
    }

    Day last(Node point) const { return last_[static_cast<std::size_t>(point)]; }

    double total() const {
        double sum = 0;
        for (Node point : instance_.active_points()) {
            sum += end_[static_cast<std::size_t>(point)];
        }
        return sum;
    }

    double left_after(Node point, Day day) const {
        double level = 0;
        for (Day t = day + 1; t < plan_.end(); ++t) {
            level += instance_.demand().at(t, point);
        }
        return level;
    }

    double level_on(Node point, Day day) const {
        const Day from = last(point) + 1;
        double level = from <= plan_.start() ? start_.level_kg[static_cast<std::size_t>(point)] : 0.0;
        for (Day t = std::max(from, plan_.start()); t <= day; ++t) {
            level += instance_.demand().at(t, point);
        }
        return level;
    }

    std::size_t offset(Day day) const { return static_cast<std::size_t>(day - plan_.start()); }

    bool fits(Node point, Day day) const { return level_on(point, day) <= room_[offset(day)]; }

    void collect(Node point, Day day) {
        room_[offset(day)] -= level_on(point, day);
        plan_.add(day, point);
        last_[static_cast<std::size_t>(point)] = day;
        end_[static_cast<std::size_t>(point)] = left_after(point, day);
        changed_.insert(day);
        ++added_;
    }

    const Instance& instance_;
    const State& start_;
    Plan& plan_;
    const FinalFill& final_fill_;
    std::vector<Day> last_;
    std::vector<double> end_;
    std::vector<double> room_;
    std::vector<Day> working_;
    std::set<Day> changed_;
    std::int64_t added_ = 0;
};

}

std::vector<Day> meet_final_fill(const Instance& instance, const Fleet& fleet, const State& start, Plan& plan,
                                 const FinalFill& final_fill, double total_limit_kg, Report* report) {
    if (!final_fill.enabled) {
        return {};
    }
    Closing closing(instance, fleet, start, plan, final_fill);
    std::vector<Day> changed = closing.run(total_limit_kg);
    count(report, "final_fill_collections", closing.added());
    return changed;
}

}
