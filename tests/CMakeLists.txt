# Standalone input regression: also runnable without Qt or hardware.
add_executable(mario_charge_signal_regression mario_charge_signal_regression.cpp)
target_include_directories(mario_charge_signal_regression PRIVATE "${PROJECT_SOURCE_DIR}/include")
add_test(NAME mario_charge_signal_regression COMMAND mario_charge_signal_regression)

# The explicit CI target list already builds game_factory_regression.
# Build this standalone CTest binary with it, even in a target-only build.
if(TARGET game_factory_regression)
    add_dependencies(game_factory_regression mario_charge_signal_regression)
endif()
