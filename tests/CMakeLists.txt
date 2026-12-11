file(GLOB_RECURSE TLOR_TEST_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/core/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/support/*.cpp)

add_executable(tlor_tests ${TLOR_TEST_SOURCES})
target_include_directories(tlor_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tlor_tests PRIVATE tlor_core doctest nlohmann_json)
target_compile_definitions(tlor_tests PRIVATE TLOR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
doctest_discover_tests(tlor_tests)

add_executable(tlor_check_isolation ${CMAKE_CURRENT_SOURCE_DIR}/check_isolation/main.cpp)
target_link_libraries(tlor_check_isolation PRIVATE tlor_check tlor_model)
add_test(NAME check-isolation COMMAND tlor_check_isolation)

if(GIT_FOUND)
    add_test(NAME build-info-commit
            COMMAND ${CMAKE_COMMAND} -DGIT=${GIT_EXECUTABLE} -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
            -DHEADER=${TLOR_GENERATED_DIR}/tlor/detail/build_info.hpp
            -P ${CMAKE_CURRENT_SOURCE_DIR}/build_info/check_commit.cmake)
endif()

file(GLOB_RECURSE TLOR_CAPI_TEST_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/capi/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/capi/*.c)
add_executable(tlor_capi_tests ${TLOR_CAPI_TEST_SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/support/small_arrays.cpp)
target_include_directories(tlor_capi_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tlor_capi_tests PRIVATE tlor doctest)
target_compile_definitions(tlor_capi_tests PRIVATE TLOR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
doctest_discover_tests(tlor_capi_tests)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    execute_process(COMMAND ${Python3_EXECUTABLE} -c "import numpy, pytest"
            RESULT_VARIABLE tlor_python_ready OUTPUT_QUIET ERROR_QUIET)
    if(tlor_python_ready EQUAL 0)
        add_test(NAME python
                COMMAND ${Python3_EXECUTABLE} -m pytest -q -p no:cacheprovider ${CMAKE_SOURCE_DIR}/python/tests)
        set_tests_properties(python PROPERTIES
                ENVIRONMENT "TLOR_LIBRARY=$<TARGET_FILE:tlor>;PYTHONDONTWRITEBYTECODE=1"
                ENVIRONMENT_MODIFICATION "PYTHONPATH=path_list_prepend:${CMAKE_SOURCE_DIR}/python"
                LABELS python)
    else()
        message(STATUS "Python tests disabled: numpy or pytest is missing for ${Python3_EXECUTABLE}")
    endif()
else()
    message(STATUS "Python tests disabled: no Python 3 interpreter found")
endif()

set(TLOR_APP_FIXTURE ${CMAKE_SOURCE_DIR}/tests/fixtures/tiny)
set(TLOR_APP_OUT ${CMAKE_BINARY_DIR}/app-test)
set(TLOR_APP_REQUIRED --tables ${TLOR_APP_FIXTURE} --maps ${TLOR_APP_FIXTURE}
        --service-time ${TLOR_APP_FIXTURE}/service_time.csv --out ${TLOR_APP_OUT}
        --trucks 1 --truck-capacity-kg 1000 --truck-max-work-s 28800)
add_test(NAME app.clean COMMAND ${CMAKE_COMMAND} -E rm -rf ${TLOR_APP_OUT})
set_tests_properties(app.clean PROPERTIES FIXTURES_SETUP app_clean)
add_test(NAME app.run COMMAND $<TARGET_FILE:tlor_app> ${TLOR_APP_REQUIRED} --horizon 2 --report ${TLOR_APP_OUT}/report.json)
set_tests_properties(app.run PROPERTIES FIXTURES_REQUIRED app_clean FIXTURES_SETUP app
        PASS_REGULAR_EXPRESSION "distance_m [0-9]")
add_test(NAME app.outputs COMMAND ${CMAKE_COMMAND} -DOUT=${TLOR_APP_OUT} -P ${CMAKE_CURRENT_SOURCE_DIR}/app/check_outputs.cmake)
set_tests_properties(app.outputs PROPERTIES FIXTURES_REQUIRED app)

function(tlor_app_exit_test name expect stderr)
    list(JOIN ARGN "," arguments)
    add_test(NAME app.${name} COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:tlor_app> -DEXPECT=${expect}
            "-DSTDERR=${stderr}" "-DARGS=${arguments}" -P ${CMAKE_CURRENT_SOURCE_DIR}/app/expect_exit.cmake)
endfunction()
tlor_app_exit_test(usage 2 "usage: TLOR" --bogus)
tlor_app_exit_test(missing-value 2 "--horizon needs a value" ${TLOR_APP_REQUIRED} --horizon)
tlor_app_exit_test(missing-option 2 "--trucks is required" --tables ${TLOR_APP_FIXTURE} --maps ${TLOR_APP_FIXTURE}
        --out ${TLOR_APP_OUT}-missing --truck-capacity-kg 1000 --truck-max-work-s 28800)
tlor_app_exit_test(bad-number 2 "--step" ${TLOR_APP_REQUIRED} --step 1.5)
tlor_app_exit_test(bad-param 2 "--param" ${TLOR_APP_REQUIRED} --param threshold=1)
tlor_app_exit_test(library-error 1 "active_points.csv" --tables ${TLOR_APP_FIXTURE}/nowhere --maps ${TLOR_APP_FIXTURE}
        --out ${TLOR_APP_OUT}-error --trucks 1 --truck-capacity-kg 1000 --truck-max-work-s 28800)
tlor_app_exit_test(unknown-method 1 "unknown" ${TLOR_APP_REQUIRED} --route nowhere)
tlor_app_exit_test(bad-initial-fill 2 "--initial-fill expects data or a fill rate" ${TLOR_APP_REQUIRED} --initial-fill 2)
tlor_app_exit_test(bad-final-fill 1 "final fill parameter 'bogus'" ${TLOR_APP_REQUIRED} --param final_fill.bogus=1)
set(TLOR_APP_NO_INVENTORY ${CMAKE_BINARY_DIR}/app-fixture-no-inventory)
file(COPY ${TLOR_APP_FIXTURE}/ DESTINATION ${TLOR_APP_NO_INVENTORY} PATTERN inventory_boundaries.csv EXCLUDE)
set(TLOR_APP_NO_INVENTORY_REQUIRED --tables ${TLOR_APP_NO_INVENTORY} --maps ${TLOR_APP_NO_INVENTORY}
        --service-time ${TLOR_APP_NO_INVENTORY}/service_time.csv --out ${TLOR_APP_OUT}-no-inventory
        --trucks 1 --truck-capacity-kg 1000 --truck-max-work-s 28800)
tlor_app_exit_test(initial-fill-needs-data 1 "inventory_boundaries.csv" ${TLOR_APP_NO_INVENTORY_REQUIRED})
tlor_app_exit_test(initial-fill-rate 0 "^$" ${TLOR_APP_NO_INVENTORY_REQUIRED} --initial-fill 0.5)

set(TLOR_APP_CONFIG ${CMAKE_BINARY_DIR}/app-config)
function(tlor_app_config name json)
    string(CONFIGURE "${json}" json @ONLY)
    file(WRITE ${TLOR_APP_CONFIG}/${name}.json "${json}")
endfunction()
set(TLOR_APP_ALL_OPTIONS --tables ${TLOR_APP_FIXTURE} --maps ${TLOR_APP_FIXTURE}
        --service-time ${TLOR_APP_FIXTURE}/service_time.csv --out ${TLOR_APP_OUT}-cli
        --trucks 1 --truck-capacity-kg 1000 --truck-max-work-s 28800 --first 2023-04-14 --last 2 --horizon 2 --step 1
        --schedule threshold --route nearest_neighbour --improve shift_day
        --param schedule.threshold=0.5 --param route.criterion=duration --param improve.max_iterations=50
        --param improve.seed=3 --param evaluation.low_fill_threshold=0.4 --initial-fill 0.4
        --param final_fill.max_fill=0.9 --param final_fill.below_threshold=false
        --weight distance_m=1 --weight overflow_point_days=1e6 --check-each-step --report ${TLOR_APP_OUT}-cli/report.json)
tlor_app_config(all-options [=[{
    "tables": "@TLOR_APP_FIXTURE@", "maps": "@TLOR_APP_FIXTURE@",
    "service-time": "@TLOR_APP_FIXTURE@/service_time.csv", "out": "@TLOR_APP_OUT@-json",
    "trucks": 1, "truck-capacity-kg": 1000, "truck-max-work-s": 28800,
    "first": "2023-04-14", "last": 2, "horizon": 2, "step": 1,
    "schedule": "threshold", "route": "nearest_neighbour", "improve": "shift_day",
    "param": {
        "schedule": {"threshold": 0.5}, "route": {"criterion": "duration"},
        "improve": {"max_iterations": 50, "seed": 3}, "evaluation": {"low_fill_threshold": 0.4},
        "final_fill": {"max_fill": 0.9, "below_threshold": false}
    },
    "initial-fill": 0.4,
    "weight": {"distance_m": 1, "overflow_point_days": 1e6},
    "weekends-off": false, "check-each-step": true, "report": "@TLOR_APP_OUT@-json/report.json"
}]=])
list(JOIN TLOR_APP_ALL_OPTIONS "," TLOR_APP_ALL_ARGS)
add_test(NAME app.config-parity COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:tlor_app> "-DARGS=${TLOR_APP_ALL_ARGS}"
        -DCONFIG=${TLOR_APP_CONFIG}/all-options.json -DCLI_OUT=${TLOR_APP_OUT}-cli -DCONFIG_OUT=${TLOR_APP_OUT}-json
        -P ${CMAKE_CURRENT_SOURCE_DIR}/app/config_parity.cmake)

tlor_app_config(run [=[{
    "tables": "@TLOR_APP_FIXTURE@", "maps": "@TLOR_APP_FIXTURE@",
    "service-time": "@TLOR_APP_FIXTURE@/service_time.csv", "out": "@TLOR_APP_OUT@-config",
    "trucks": 1, "truck-capacity-kg": 1000, "truck-max-work-s": 28800
}]=])
tlor_app_config(missing-option [=[{
    "tables": "@TLOR_APP_FIXTURE@", "maps": "@TLOR_APP_FIXTURE@", "out": "@TLOR_APP_OUT@-config",
    "truck-capacity-kg": 1000, "truck-max-work-s": 28800
}]=])
tlor_app_config(bad-number [=[{"step": 1.5}]=])
tlor_app_config(unknown-key [=[{"bogus": 1}]=])
tlor_app_config(bad-flag [=[{"weekends-off": "yes"}]=])
tlor_app_config(bad-param [=[{"param": {"route": {"criterion=distance": 1}}}]=])
tlor_app_config(not-object [=[["--trucks", 1]]=])
tlor_app_config(not-json [=[{"trucks": 1]=])
tlor_app_exit_test(config-ignores-arguments 0 "other arguments are ignored"
        --trucks oops --config ${TLOR_APP_CONFIG}/run.json --bogus)
tlor_app_exit_test(config-missing-value 2 "--config needs a value" ${TLOR_APP_REQUIRED} --config)
tlor_app_exit_test(config-twice 2 "--config is given twice"
        --config ${TLOR_APP_CONFIG}/run.json --config ${TLOR_APP_CONFIG}/run.json)
tlor_app_exit_test(config-missing-option 2 "missing-option.json: --trucks is required"
        --config ${TLOR_APP_CONFIG}/missing-option.json)
tlor_app_exit_test(config-bad-number 2 "--step expects an integer" --config ${TLOR_APP_CONFIG}/bad-number.json)
tlor_app_exit_test(config-unknown-key 2 "unknown option '--bogus'" --config ${TLOR_APP_CONFIG}/unknown-key.json)
tlor_app_exit_test(config-bad-flag 2 "--weekends-off expects true or false" --config ${TLOR_APP_CONFIG}/bad-flag.json)
tlor_app_exit_test(config-bad-param 2 "--param expects names without '='" --config ${TLOR_APP_CONFIG}/bad-param.json)
tlor_app_exit_test(config-not-object 2 "expects a JSON object" --config ${TLOR_APP_CONFIG}/not-object.json)
tlor_app_exit_test(config-not-json 2 "invalid JSON" --config ${TLOR_APP_CONFIG}/not-json.json)
tlor_app_exit_test(config-missing-file 1 "cannot open" --config ${TLOR_APP_CONFIG}/nowhere.json)

set(TLOR_APP_PERIODIC --tables ${TLOR_APP_FIXTURE} --maps ${TLOR_APP_FIXTURE}
        --service-time ${TLOR_APP_FIXTURE}/service_time.csv --trucks 1 --truck-capacity-kg 1000
        --truck-max-work-s 28800 --period 2)
add_test(NAME app.periodic COMMAND $<TARGET_FILE:tlor_app> ${TLOR_APP_PERIODIC} --out ${TLOR_APP_OUT}-periodic)
set_tests_properties(app.periodic PROPERTIES PASS_REGULAR_EXPRESSION "distance_m [0-9]")
tlor_app_exit_test(period-horizon 2 "--period cannot be used with --horizon" ${TLOR_APP_REQUIRED} --period 2 --horizon 2)
tlor_app_exit_test(period-improve 2 "--period cannot be used with --improve" ${TLOR_APP_REQUIRED} --period 2
        --improve shift_day)
tlor_app_exit_test(period-range 1 "period" ${TLOR_APP_REQUIRED} --period 4)

set(TLOR_APP_PERIODIC_OPTIONS ${TLOR_APP_PERIODIC} --param schedule.threshold=0.5
        --out ${TLOR_APP_OUT}-periodic-cli --report ${TLOR_APP_OUT}-periodic-cli/report.json)
tlor_app_config(periodic [=[{
    "tables": "@TLOR_APP_FIXTURE@", "maps": "@TLOR_APP_FIXTURE@",
    "service-time": "@TLOR_APP_FIXTURE@/service_time.csv", "out": "@TLOR_APP_OUT@-periodic-json",
    "trucks": 1, "truck-capacity-kg": 1000, "truck-max-work-s": 28800, "period": 2,
    "param": {"schedule": {"threshold": 0.5}}, "report": "@TLOR_APP_OUT@-periodic-json/report.json"
}]=])
list(JOIN TLOR_APP_PERIODIC_OPTIONS "," TLOR_APP_PERIODIC_ARGS)
add_test(NAME app.config-periodic-parity COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:tlor_app>
        "-DARGS=${TLOR_APP_PERIODIC_ARGS}" -DCONFIG=${TLOR_APP_CONFIG}/periodic.json
        -DCLI_OUT=${TLOR_APP_OUT}-periodic-cli -DCONFIG_OUT=${TLOR_APP_OUT}-periodic-json
        -P ${CMAKE_CURRENT_SOURCE_DIR}/app/config_parity.cmake)

add_test(NAME tools.greedy_bound COMMAND $<TARGET_FILE:greedy_bound>)
set_tests_properties(tools.greedy_bound PROPERTIES WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        PASS_REGULAR_EXPRESSION "Number of tours: 14\nTotal distance: 934.4 km")
