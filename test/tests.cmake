# Use CTest for tests
enable_testing()
set(test_dir "${PROJECT_SOURCE_DIR}/test")
set(CTEST_OUTPUT_ON_FAILURE 1)

# Validate locales
file(GLOB locales data/*.mse-locale)
add_test(
  NAME "validate-locales"
  COMMAND perl "${test_dir}/locale/validate_locale.pl" "${PROJECT_SOURCE_DIR}/src" ${locales}
)

# Scripting language tests
add_test(
  NAME script-functions
  COMMAND magicseteditor ${test_dir}/script/script-functions.mse-script
)

# Lists of cards from other programs
add_executable(card-list-test ${test_dir}/card_list/card_list_test.cpp src/data/card_list.cpp)
target_link_libraries(card-list-test PRIVATE wxWidgets::wxWidgets ${Boost_LIBRARIES})
add_test(NAME card-lists COMMAND card-list-test)

# Fitting pictures and card backs, these files may not depend on wxWidgets
file(GLOB core_sources src/core/*.cpp)
add_executable(core-test ${test_dir}/core/core_test.cpp ${core_sources})
target_include_directories(core-test PRIVATE src)
add_test(NAME core COMMAND core-test)

# Rendering tests
# TODO
