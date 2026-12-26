add_library(engine STATIC
    src/ai/search_planner.cpp
    src/door.cpp
    src/geometry.cpp
    src/lighting.cpp
    src/navigation_grid.cpp
    src/point_shadows.cpp
    src/viewport.cpp
)
target_include_directories(engine PUBLIC include)
target_compile_features(engine PUBLIC cxx_std_23)
set_target_properties(engine PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(engine PUBLIC raylib)

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(engine-door-test tests/door.cpp)
    target_link_libraries(engine-door-test PRIVATE engine)
    add_test(NAME engine.door COMMAND engine-door-test)

    add_executable(engine-lighting-test tests/lighting.cpp)
    target_link_libraries(engine-lighting-test PRIVATE engine)
    add_test(NAME engine.aperture-light COMMAND engine-lighting-test)

    add_executable(engine-navigation-test tests/navigation_grid.cpp)
    target_link_libraries(engine-navigation-test PRIVATE engine)
    add_test(NAME engine.navigation-grid COMMAND engine-navigation-test)
endif()
