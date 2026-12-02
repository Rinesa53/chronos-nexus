
cmake_minimum_required(VERSION 3.16)

project(ChronosNexus LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(chronos_core
    src/Galaxy.cpp
    src/Dijkstra.cpp
)

target_include_directories(chronos_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(chronos_nexus
    src/main.cpp
)

target_link_libraries(chronos_nexus PRIVATE
    chronos_core
)

include(CTest)

if(BUILD_TESTING)
    add_executable(graph_tests
        tests/GraphTests.cpp
    )

    target_link_libraries(graph_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(graph_tests PRIVATE /UNDEBUG)
    else()
        target_compile_options(graph_tests PRIVATE -UNDEBUG)
    endif()

    add_test(
        NAME GalaxyGraphTests
        COMMAND graph_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(model_tests
        tests/ModelTests.cpp
    )

    target_link_libraries(model_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(model_tests PRIVATE /UNDEBUG)
    else()
        target_compile_options(model_tests PRIVATE -UNDEBUG)
    endif()

    add_test(
        NAME CivilizationModelTests
        COMMAND model_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(mission_tests
        tests/MissionTests.cpp
    )

    target_link_libraries(mission_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(mission_tests PRIVATE /UNDEBUG)
    else()
        target_compile_options(mission_tests PRIVATE -UNDEBUG)
    endif()

    add_test(
        NAME MissionFeasibilityTests
        COMMAND mission_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(scheduler_tests
        tests/SchedulerTests.cpp
    )

    target_link_libraries(scheduler_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(scheduler_tests PRIVATE /UNDEBUG)
    else()
        target_compile_options(scheduler_tests PRIVATE -UNDEBUG)
    endif()

    add_test(
        NAME MissionSchedulerTests
        COMMAND scheduler_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(prediction_tests
        tests/PredictionTests.cpp
    )

    target_link_libraries(prediction_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(prediction_tests PRIVATE /UNDEBUG)
    else()
        target_compile_options(prediction_tests PRIVATE -UNDEBUG)
    endif()

    add_test(
        NAME ResourcePredictionTests
        COMMAND prediction_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(infrastructure_tests
        tests/InfrastructureTests.cpp
    )

    target_link_libraries(infrastructure_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(infrastructure_tests PRIVATE /UNDEBUG)
    else()
        target_compile_options(infrastructure_tests PRIVATE -UNDEBUG)
    endif()

    add_test(
        NAME InfrastructureOptimizationTests
        COMMAND infrastructure_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(preventive_supply_tests
        tests/PreventiveSupplyTests.cpp
    )

    target_link_libraries(preventive_supply_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(
            preventive_supply_tests PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(
            preventive_supply_tests PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME PreventiveSupplyTests
        COMMAND preventive_supply_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(constrained_routing_tests
        tests/ConstrainedRoutingTests.cpp
    )

    target_link_libraries(constrained_routing_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(
            constrained_routing_tests PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(
            constrained_routing_tests PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME ConstrainedRoutingTests
        COMMAND constrained_routing_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(routing_integration_tests
        tests/RoutingIntegrationTests.cpp
    )

    target_link_libraries(routing_integration_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(
            routing_integration_tests PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(
            routing_integration_tests PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME RoutingIntegrationTests
        COMMAND routing_integration_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(capacity_routing_tests
        tests/CapacityRoutingTests.cpp
    )

    target_link_libraries(capacity_routing_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(
            capacity_routing_tests PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(
            capacity_routing_tests PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME CapacityRoutingTests
        COMMAND capacity_routing_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(preventive_routing_tests
        tests/PreventiveRoutingTests.cpp
    )

    target_link_libraries(preventive_routing_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(
            preventive_routing_tests PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(
            preventive_routing_tests PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME PreventiveRoutingTests
        COMMAND preventive_routing_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(resource_simulation_tests
        tests/ResourceSimulationTests.cpp
    )

    target_link_libraries(resource_simulation_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(
            resource_simulation_tests PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(
            resource_simulation_tests PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME ResourceSimulationTests
        COMMAND resource_simulation_tests
    )
endif()
if(BUILD_TESTING)
    add_executable(flight_simulation_tests
        tests/FlightSimulationTests.cpp
    )

    target_link_libraries(flight_simulation_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(
            flight_simulation_tests PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(
            flight_simulation_tests PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME FlightSimulationTests
        COMMAND flight_simulation_tests
    )
endif()
    add_executable(dynamic_event_tests
        tests/DynamicEventTests.cpp
    )

    target_link_libraries(dynamic_event_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(dynamic_event_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(dynamic_event_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME DynamicEventTests
        COMMAND dynamic_event_tests
    )
        add_executable(planet_event_tests
        tests/PlanetEventTests.cpp
    )

    target_link_libraries(planet_event_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(planet_event_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(planet_event_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME PlanetEventTests
        COMMAND planet_event_tests
    )
        add_executable(ship_event_tests
        tests/ShipEventTests.cpp
    )

    target_link_libraries(ship_event_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(ship_event_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(ship_event_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME ShipEventTests
        COMMAND ship_event_tests
    )
        add_executable(plan_dependency_tests
        tests/PlanDependencyTests.cpp
    )

    target_link_libraries(plan_dependency_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(plan_dependency_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(plan_dependency_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME PlanDependencyTests
        COMMAND plan_dependency_tests
    )
        add_executable(plan_tracking_tests
        tests/PlanTrackingTests.cpp
    )

    target_link_libraries(plan_tracking_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(plan_tracking_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(plan_tracking_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME PlanTrackingTests
        COMMAND plan_tracking_tests
    )
        add_executable(waiting_repair_tests
        tests/WaitingRepairTests.cpp
    )

    target_link_libraries(waiting_repair_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(waiting_repair_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(waiting_repair_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME WaitingRepairTests
        COMMAND waiting_repair_tests
    )
        add_executable(automatic_repair_tests
        tests/AutomaticRepairTests.cpp
    )

    target_link_libraries(automatic_repair_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(automatic_repair_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(automatic_repair_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME AutomaticRepairTests
        COMMAND automatic_repair_tests
    )
        add_executable(in_transit_repair_tests
        tests/InTransitRepairTests.cpp
    )

    target_link_libraries(in_transit_repair_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(in_transit_repair_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(in_transit_repair_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME InTransitRepairTests
        COMMAND in_transit_repair_tests
    )
        add_executable(mission_coordinator_tests
        tests/MissionCoordinatorTests.cpp
    )

    target_link_libraries(mission_coordinator_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(mission_coordinator_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(mission_coordinator_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME MissionCoordinatorTests
        COMMAND mission_coordinator_tests
    )
        add_executable(civilization_simulation_tests
        tests/CivilizationSimulationTests.cpp
    )

    target_link_libraries(civilization_simulation_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(civilization_simulation_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(civilization_simulation_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME CivilizationSimulationTests
        COMMAND civilization_simulation_tests
    )
        add_executable(supply_source_tests
        tests/SupplySourceTests.cpp
    )

    target_link_libraries(supply_source_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(supply_source_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(supply_source_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME SupplySourceTests
        COMMAND supply_source_tests
    )
        add_executable(preventive_coordinator_tests
        tests/PreventiveCoordinatorTests.cpp
    )

    target_link_libraries(preventive_coordinator_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(preventive_coordinator_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(preventive_coordinator_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME PreventiveCoordinatorTests
        COMMAND preventive_coordinator_tests
    )
        add_executable(uncertainty_tests
        tests/UncertaintyTests.cpp
    )

    target_link_libraries(uncertainty_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(uncertainty_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(uncertainty_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME UncertaintyTests
        COMMAND uncertainty_tests
    )
        add_executable(stochastic_flight_tests
        tests/StochasticFlightTests.cpp
    )

    target_link_libraries(stochastic_flight_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(stochastic_flight_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(stochastic_flight_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME StochasticFlightTests
        COMMAND stochastic_flight_tests
    )
        add_executable(robust_planning_tests
        tests/RobustPlanningTests.cpp
    )

    target_link_libraries(robust_planning_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(robust_planning_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(robust_planning_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME RobustPlanningTests
        COMMAND robust_planning_tests
    )
        add_executable(stock_reservation_tests
        tests/StockReservationTests.cpp
    )

    target_link_libraries(stock_reservation_tests
        PRIVATE chronos_core
    )

    if(MSVC)
        target_compile_options(stock_reservation_tests
            PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(stock_reservation_tests
            PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME StockReservationTests
        COMMAND stock_reservation_tests
    )
if(BUILD_TESTING)
    add_executable(construction_tests
        tests/ConstructionTests.cpp
    )

    target_link_libraries(construction_tests PRIVATE
        chronos_core
    )

    if(MSVC)
        target_compile_options(
            construction_tests PRIVATE /UNDEBUG
        )
    else()
        target_compile_options(
            construction_tests PRIVATE -UNDEBUG
        )
    endif()

    add_test(
        NAME ConstructionTests
        COMMAND construction_tests
    )
endif()