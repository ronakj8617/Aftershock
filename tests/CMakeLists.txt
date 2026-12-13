add_executable(aftershock_tests
  test_state_machine.cpp
  test_scheduler.cpp
  test_scenarios.cpp
  test_determinism.cpp
  test_explore.cpp
  test_engine.cpp
  test_trace.cpp
  test_interleaving.cpp
)
target_link_libraries(aftershock_tests PRIVATE aftershock GTest::gtest_main)
aftershock_set_warnings(aftershock_tests)

include(GoogleTest)
gtest_discover_tests(aftershock_tests DISCOVERY_TIMEOUT 60)
