#include <doctest/doctest.h>

#include <tlor/final_fill.hpp>

#include "support/synthetic.hpp"

#include <cmath>
#include <limits>
#include <string>

using tlor::Status;
using tlor::test::status_of;

namespace {

tlor::Params params(std::string name, tlor::Value value) {
    tlor::Params p;
    p.set(std::move(name), std::move(value));
    return p;
}

}

TEST_CASE("final fill: defaults") {
    const auto f = tlor::FinalFill::from_params({});
    CHECK(f.enabled);
    CHECK(f.max_total_ratio == 1.0);
    CHECK(f.max_fill == 1.0);
    CHECK(f.below_threshold);
}

TEST_CASE("final fill: reads its parameters") {
    tlor::Params p;
    p.set("enabled", false);
    p.set("max_total_ratio", std::int64_t{2});
    p.set("max_fill", 0.5);
    p.set("below_threshold", false);
    const auto f = tlor::FinalFill::from_params(p);
    CHECK_FALSE(f.enabled);
    CHECK(f.max_total_ratio == 2.0);
    CHECK(f.max_fill == 0.5);
    CHECK_FALSE(f.below_threshold);
    CHECK(tlor::FinalFill::from_params(f.to_params()).max_fill == 0.5);
    CHECK(f.to_params().values().size() == 4);
}

TEST_CASE("final fill: rejects unknown names and bad values") {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(status_of([&] { (void)tlor::FinalFill::from_params(params("max_level", 1.0)); }) == Status::invalid_param);
    CHECK(status_of([&] { (void)tlor::FinalFill::from_params(params("enabled", 1.0)); }) == Status::invalid_param);
    CHECK(status_of([&] { (void)tlor::FinalFill::from_params(params("max_fill", true)); }) == Status::invalid_param);
    CHECK(status_of([&] { (void)tlor::FinalFill::from_params(params("max_fill", -0.1)); }) == Status::invalid_param);
    CHECK(status_of([&] { (void)tlor::FinalFill::from_params(params("max_total_ratio", nan)); }) ==
          Status::invalid_param);
}

TEST_CASE("final fill: limit of a point is the lower of max_fill and its threshold") {
    auto inst = tlor::test::small_instance();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    inst.set_attribute("threshold", {0.6, nan, 0.9, 0.6, nan, nan});
    tlor::FinalFill f;
    f.max_fill = 0.8;
    CHECK(f.point_limit_kg(inst, 0) == doctest::Approx(60));
    CHECK(f.point_limit_kg(inst, 1) == doctest::Approx(80));
    CHECK(f.point_limit_kg(inst, 2) == doctest::Approx(80));
    f.below_threshold = false;
    CHECK(f.point_limit_kg(inst, 0) == doctest::Approx(80));
    f.enabled = false;
    CHECK(std::isinf(f.point_limit_kg(inst, 0)));
}

TEST_CASE("final fill: total limit is a multiple of the points' mass at the start") {
    auto inst = tlor::test::small_instance();
    tlor::State start = tlor::State::initial(6);
    start.level_kg = {10, 20, 30, 40, 500, 600};
    tlor::FinalFill f;
    f.max_total_ratio = 1.5;
    CHECK(f.total_limit_kg(inst, start) == doctest::Approx(150));
    f.enabled = false;
    CHECK(std::isinf(f.total_limit_kg(inst, start)));
}
