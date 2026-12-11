#include <tlor/check.hpp>
#include <tlor/error.hpp>
#include <tlor/evaluate.hpp>
#include <tlor/fleet.hpp>
#include <tlor/indicators.hpp>
#include <tlor/io.hpp>
#include <tlor/params.hpp>
#include <tlor/pipeline.hpp>
#include <tlor/report.hpp>
#include <tlor/state.hpp>

#include "io/csv.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::string_view usage =
    "usage: TLOR --tables DIR --maps DIR --out DIR --trucks N --truck-capacity-kg X --truck-max-work-s X\n"
    "            [--service-time FILE] [--first D] [--last D] [--horizon H] [--step K]\n"
    "            [--schedule NAME] [--route NAME] [--improve NAME]\n"
    "            [--param schedule|route|improve|evaluation|final_fill.NAME=VALUE]... [--weight NAME=VALUE]...\n"
    "            [--initial-fill data|RATE] [--weekends-off] [--report FILE] [--check-each-step] [--period N]\n"
    "   or: TLOR --config FILE\n"
    "D is a day index or a YYYY-MM-DD date. --period N repeats an N-day pattern over [first, last]; it excludes\n"
    "--horizon, --step, --improve and --check-each-step. --initial-fill fills the containers on the first day from\n"
    "inventory_boundaries.csv (data, the default) or to RATE, from 0 to 1, of their capacity. The final_fill\n"
    "parameters (enabled, max_total_ratio, max_fill, below_threshold) bound the waste left after the last day.\n"
    "The --config FILE is a JSON object holding the same options, named without their leading --; every other\n"
    "argument is then ignored.\n";

class UsageError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct Options {
    std::filesystem::path tables;
    std::filesystem::path maps;
    std::filesystem::path out;
    std::filesystem::path service_time;
    std::filesystem::path report;
    std::int32_t trucks = 0;
    double capacity_kg = 0;
    double max_work_s = 0;
    std::optional<std::string> first;
    std::optional<std::string> last;
    std::int32_t horizon = 7;
    std::int32_t step = 1;
    std::optional<std::int32_t> period;
    tlor::MethodChoice schedule{"threshold", {}};
    tlor::MethodChoice route{"nearest_neighbour", {}};
    std::optional<tlor::MethodChoice> improve;
    tlor::Params improve_params;
    tlor::Params evaluation;
    tlor::Params final_fill;
    tlor::Params weights;
    std::optional<double> initial_fill_rate;
    bool weekends_off = false;
    bool check_each_step = false;
};

std::int32_t integer_of(std::string_view option, std::string_view text) {
    const auto value = tlor::io::parse_integer(text);
    if (!value || *value < std::numeric_limits<std::int32_t>::min() ||
        *value > std::numeric_limits<std::int32_t>::max()) {
        throw UsageError(std::string(option) + " expects an integer, not '" + std::string(text) + "'");
    }
    return static_cast<std::int32_t>(*value);
}

double number_of(std::string_view option, std::string_view text) {
    const auto value = tlor::io::parse_double(text);
    if (!value) {
        throw UsageError(std::string(option) + " expects a number, not '" + std::string(text) + "'");
    }
    return *value;
}

tlor::Value value_of(std::string_view text) {
    if (const auto value = tlor::io::parse_integer(text)) {
        return *value;
    }
    if (const auto value = tlor::io::parse_double(text)) {
        return *value;
    }
    if (text == "true" || text == "false") {
        return text == "true";
    }
    return std::string(text);
}

std::pair<std::string, tlor::Value> assignment(std::string_view option, std::string_view text) {
    const auto equal = text.find('=');
    if (equal == std::string_view::npos || equal == 0) {
        throw UsageError(std::string(option) + " expects NAME=VALUE, not '" + std::string(text) + "'");
    }
    return {std::string(text.substr(0, equal)), value_of(text.substr(equal + 1))};
}

void add_param(Options& o, std::string_view text) {
    const auto dot = text.find('.');
    const auto target = text.substr(0, dot == std::string_view::npos ? 0 : dot);
    tlor::Params* params = target == "schedule"     ? &o.schedule.params
                           : target == "route"      ? &o.route.params
                           : target == "improve"    ? &o.improve_params
                           : target == "evaluation" ? &o.evaluation
                           : target == "final_fill" ? &o.final_fill
                                                    : nullptr;
    if (params == nullptr) {
        throw UsageError("--param expects schedule|route|improve|evaluation|final_fill.NAME=VALUE, not '" +
                         std::string(text) + "'");
    }
    auto [name, value] = assignment("--param", text.substr(dot + 1));
    params->set(std::move(name), std::move(value));
}

std::optional<double> initial_fill_of(std::string_view text) {
    if (text == "data") {
        return std::nullopt;
    }
    const auto rate = tlor::io::parse_double(text);
    if (!rate || !(*rate >= 0 && *rate <= 1)) {
        throw UsageError("--initial-fill expects data or a fill rate from 0 to 1, not '" + std::string(text) + "'");
    }
    return rate;
}

Options parse(std::span<const std::string> args) {
    Options o;
    std::set<std::string, std::less<>> seen;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view option = args[i];
        const auto value = [&]() -> std::string_view {
            if (i + 1 >= args.size()) {
                throw UsageError(std::string(option) + " needs a value");
            }
            return args[++i];
        };
        if (option != "--param" && option != "--weight" && !seen.insert(std::string(option)).second) {
            throw UsageError(std::string(option) + " is given twice");
        }
        if (option == "--tables") {
            o.tables = std::filesystem::path(value());
        } else if (option == "--maps") {
            o.maps = std::filesystem::path(value());
        } else if (option == "--out") {
            o.out = std::filesystem::path(value());
        } else if (option == "--service-time") {
            o.service_time = std::filesystem::path(value());
        } else if (option == "--report") {
            o.report = std::filesystem::path(value());
        } else if (option == "--trucks") {
            o.trucks = integer_of(option, value());
            if (o.trucks < 1) {
                throw UsageError("--trucks expects at least 1");
            }
        } else if (option == "--truck-capacity-kg") {
            o.capacity_kg = number_of(option, value());
        } else if (option == "--truck-max-work-s") {
            o.max_work_s = number_of(option, value());
        } else if (option == "--first") {
            o.first = std::string(value());
        } else if (option == "--last") {
            o.last = std::string(value());
        } else if (option == "--horizon") {
            o.horizon = integer_of(option, value());
        } else if (option == "--step") {
            o.step = integer_of(option, value());
        } else if (option == "--period") {
            o.period = integer_of(option, value());
        } else if (option == "--schedule") {
            o.schedule.name = value();
        } else if (option == "--route") {
            o.route.name = value();
        } else if (option == "--improve") {
            o.improve = tlor::MethodChoice{std::string(value()), {}};
        } else if (option == "--param") {
            add_param(o, value());
        } else if (option == "--weight") {
            auto [name, weight] = assignment(option, value());
            o.weights.set(std::move(name), std::move(weight));
        } else if (option == "--initial-fill") {
            o.initial_fill_rate = initial_fill_of(value());
        } else if (option == "--weekends-off") {
            o.weekends_off = true;
        } else if (option == "--check-each-step") {
            o.check_each_step = true;
        } else {
            throw UsageError("unknown option '" + std::string(option) + "'");
        }
    }
    for (const auto* required : {"--tables", "--maps", "--out", "--trucks", "--truck-capacity-kg", "--truck-max-work-s"}) {
        if (!seen.contains(required)) {
            throw UsageError(std::string(required) + " is required");
        }
    }
    if (o.period) {
        for (const auto* excluded : {"--horizon", "--step", "--improve", "--check-each-step"}) {
            if (seen.contains(excluded)) {
                throw UsageError(std::string("--period cannot be used with ") + excluded);
            }
        }
        if (!seen.contains("--schedule")) {
            o.schedule.name = "frequency";
        }
    }
    if (o.improve) {
        o.improve->params = o.improve_params;
    } else if (!o.improve_params.values().empty()) {
        throw UsageError("--param improve.NAME=VALUE needs --improve");
    }
    return o;
}

tlor::Day day_of(std::string_view option, const std::string& text, std::chrono::sys_days first_date) {
    if (tlor::io::parse_integer(text)) {
        return integer_of(option, text);
    }
    if (text.find('-') != std::string::npos) {
        return static_cast<tlor::Day>((tlor::parse_date(text) - first_date).count());
    }
    throw UsageError(std::string(option) + " expects a day index or a YYYY-MM-DD date, not '" + text + "'");
}

tlor::Fleet fleet_of(const Options& o, const tlor::Instance& instance, std::chrono::sys_days first_date) {
    const auto trucks = static_cast<std::size_t>(o.trucks);
    std::vector<std::uint8_t> available(static_cast<std::size_t>(instance.day_count()) * trucks, 1);
    if (o.weekends_off) {
        for (tlor::Day day = 0; day < instance.day_count(); ++day) {
            const std::chrono::weekday weekday{first_date + std::chrono::days{day}};
            if (weekday == std::chrono::Saturday || weekday == std::chrono::Sunday) {
                std::fill_n(available.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(day) * trucks),
                            trucks, std::uint8_t{0});
            }
        }
    }
    return {std::vector<tlor::Truck>(trucks, tlor::Truck{o.capacity_kg, o.max_work_s}), instance.day_count(),
            std::move(available)};
}

std::string number(double value) {
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof buffer, value);
    return {buffer, result.ptr};
}

std::string command_line(std::span<const std::string> args) {
    std::string text = "TLOR";
    for (const auto& arg : args) {
        text += ' ';
        text += tlor::io::shown(std::filesystem::path(arg));
    }
    return text;
}

std::string text_of(const std::string& option, const nlohmann::json& value) {
    if (value.is_string()) {
        return value.get<std::string>();
    }
    if (value.is_number() || value.is_boolean()) {
        return value.dump();
    }
    throw UsageError(option + " expects a string, a number or a boolean, not " + value.dump());
}

const nlohmann::json& object_of(const std::string& option, const nlohmann::json& value) {
    if (!value.is_object()) {
        throw UsageError(option + " expects a JSON object, not " + value.dump());
    }
    return value;
}

std::string assignment_of(const std::string& option, const std::string& name, const nlohmann::json& value) {
    if (name.find('=') != std::string::npos) {
        throw UsageError(option + " expects names without '=', not '" + name + "'");
    }
    return name + '=' + text_of(option + ' ' + name, value);
}

std::vector<std::string> arguments_of(const nlohmann::json& config) {
    std::vector<std::string> args;
    for (const auto& [key, value] : object_of("the configuration", config).items()) {
        const std::string option = "--" + key;
        if (key == "param") {
            for (const auto& [step, params] : object_of(option, value).items()) {
                if (step.find('.') != std::string::npos) {
                    throw UsageError(option + " expects steps without '.', not '" + step + "'");
                }
                for (const auto& [name, param] : object_of(option + ' ' + step, params).items()) {
                    args.insert(args.end(), {option, assignment_of(option, step + '.' + name, param)});
                }
            }
        } else if (key == "weight") {
            for (const auto& [name, weight] : object_of(option, value).items()) {
                args.insert(args.end(), {option, assignment_of(option, name, weight)});
            }
        } else if (key == "weekends-off" || key == "check-each-step") {
            if (!value.is_boolean()) {
                throw UsageError(option + " expects true or false, not " + value.dump());
            }
            if (value.get<bool>()) {
                args.push_back(option);
            }
        } else {
            args.insert(args.end(), {option, text_of(option, value)});
        }
    }
    return args;
}

std::vector<std::string> arguments_of(const std::filesystem::path& file) {
    const std::string text = tlor::io::read_text(file);
    nlohmann::json config;
    try {
        config = nlohmann::json::parse(text);
    } catch (const nlohmann::json::exception& e) {
        throw UsageError(std::string("invalid JSON: ") + e.what());
    }
    return arguments_of(config);
}

std::optional<std::filesystem::path> config_of(std::span<char*> args) {
    const auto is_config = [](const char* arg) { return std::string_view(arg) == "--config"; };
    const auto config = std::ranges::find_if(args, is_config);
    if (config == args.end()) {
        return std::nullopt;
    }
    if (std::next(config) == args.end()) {
        throw UsageError("--config needs a value");
    }
    if (std::ranges::find_if(std::next(config, 2), args.end(), is_config) != args.end()) {
        throw UsageError("--config is given twice");
    }
    return std::filesystem::path(*std::next(config));
}

struct Outcome {
    tlor::Solution solution;
    tlor::Evaluation evaluation;
    std::vector<tlor::Violation> violations;
};

Outcome solve(const Options& o, const tlor::Instance& instance, const tlor::Fleet& fleet, const tlor::State& initial,
              tlor::Day first, tlor::Day last, tlor::Report* report) {
    if (o.period) {
        tlor::PeriodicOptions options;
        options.first_day = first;
        options.last_day = last;
        options.period = *o.period;
        options.schedule = o.schedule;
        options.route = o.route;
        options.weights = o.weights;
        options.evaluation = o.evaluation;
        options.final_fill = o.final_fill;
        auto result = tlor::run_periodic(instance, fleet, initial, options, nullptr, report);
        return {std::move(result.solution), std::move(result.evaluation), std::move(result.violations)};
    }
    tlor::RollingOptions options;
    options.first_day = first;
    options.last_day = last;
    options.horizon = o.horizon;
    options.step = o.step;
    options.schedule = o.schedule;
    options.route = o.route;
    options.improve = o.improve;
    options.weights = o.weights;
    options.evaluation = o.evaluation;
    options.final_fill = o.final_fill;
    options.check_each_step = o.check_each_step;
    auto result = tlor::run_rolling(instance, fleet, initial, options, nullptr, report);
    return {std::move(result.solution), std::move(result.evaluation), std::move(result.violations)};
}

tlor::State initial_state(const Options& o, const tlor::Instance& instance) {
    if (o.initial_fill_rate) {
        return tlor::State::filled(instance, *o.initial_fill_rate);
    }
    if (instance.attribute(tlor::initial_level_attribute) == nullptr) {
        throw tlor::Error(tlor::Status::invalid_argument,
                          "--initial-fill data needs inventory_boundaries.csv in " + tlor::io::shown(o.tables) +
                              "; give a fill rate instead, such as --initial-fill 0 for empty containers");
    }
    return tlor::State::initial(instance);
}

int run(std::span<const std::string> args, const std::optional<std::filesystem::path>& config) {
    const Options o = parse(args);
    auto loaded = tlor::load_instance({o.tables, o.maps, o.service_time, true});
    const tlor::Instance& instance = loaded.instance;
    const tlor::Fleet fleet = fleet_of(o, instance, loaded.first_date);
    const tlor::Day first = o.first ? day_of("--first", *o.first, loaded.first_date) : 0;
    const tlor::Day last = o.last ? day_of("--last", *o.last, loaded.first_date) : instance.day_count() - 1;

    std::optional<tlor::Report> report;
    if (!o.report.empty()) {
        report.emplace();
        report->set_context("command_line", command_line(args));
        report->set_context("first_date", tlor::format_date(loaded.first_date));
        report->set_context("initial_fill", o.initial_fill_rate ? number(*o.initial_fill_rate) : "data");
        if (config) {
            report->set_context("config", tlor::io::shown(*config));
        }
    }
    const tlor::State initial = initial_state(o, instance);
    const Outcome result = solve(o, instance, fleet, initial, first, last, report ? &*report : nullptr);
    tlor::write_solution(o.out, instance, initial, result.solution, instance.demand(), loaded.first_date);
    if (report) {
        report->write_json(o.report);
    }

    for (std::string_view name : tlor::indicator_names) {
        std::cout << name << ' ' << number(result.evaluation.total.at(name)) << '\n';
    }
    std::map<std::string, int, std::less<>> violations;
    for (const auto& violation : result.violations) {
        ++violations[std::string(tlor::to_string(violation.kind))];
    }
    std::cout << "violations " << result.violations.size() << '\n';
    for (const auto& [kind, count] : violations) {
        std::cout << "violations." << kind << ' ' << count << '\n';
    }
    return 0;
}

int run(std::span<char*> args) {
    const auto config = config_of(args);
    if (!config) {
        return run(std::vector<std::string>(args.begin(), args.end()), std::nullopt);
    }
    if (args.size() > 2) {
        std::cerr << "TLOR: --config is given, the other arguments are ignored\n";
    }
    try {
        return run(arguments_of(*config), config);
    } catch (const UsageError& e) {
        throw UsageError(tlor::io::shown(*config) + ": " + e.what());
    }
}

}

int main(int argc, char** argv) {
    const std::span<char*> args(argv + 1, static_cast<std::size_t>(argc > 0 ? argc - 1 : 0));
    try {
        if (args.size() == 1 && (std::string_view(args[0]) == "--help" || std::string_view(args[0]) == "-h")) {
            std::cout << usage;
            return 0;
        }
        return run(args);
    } catch (const UsageError& e) {
        std::cerr << "TLOR: " << e.what() << '\n' << usage;
        return 2;
    } catch (const tlor::Error& e) {
        std::cerr << "TLOR: " << tlor::to_string(e.status()) << ": " << e.what() << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "TLOR: " << e.what() << '\n';
        return 1;
    }
}
