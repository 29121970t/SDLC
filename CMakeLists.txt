cmake_minimum_required(VERSION 3.16)
project(kinovector LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)

# --- libpq ---------------------------------------------------------------
find_path(LIBPQ_INCLUDE_DIR libpq-fe.h)
find_library(LIBPQ_LIBRARY NAMES pq)

if(LIBPQ_INCLUDE_DIR AND LIBPQ_LIBRARY)
    set(KINOVECTOR_WITH_POSTGRES ON)
    message(STATUS "libpq найден: ${LIBPQ_LIBRARY}")
else()
    set(KINOVECTOR_WITH_POSTGRES OFF)
    message(WARNING "libpq не найден: режим PostgreSQL будет отключён")
endif()

# --- Ядро ----------------------------------------------------------------
add_library(kinovector_core STATIC
    src/kinovector/domain.cpp
    src/kinovector/in_memory_repository.cpp
    src/kinovector/services.cpp
    src/kinovector/demo.cpp
)
target_include_directories(kinovector_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(kinovector_core PUBLIC cxx_std_20)

if(KINOVECTOR_WITH_POSTGRES)
    target_sources(kinovector_core PRIVATE src/kinovector/postgres_repository.cpp)
    target_include_directories(kinovector_core PRIVATE ${LIBPQ_INCLUDE_DIR})
    target_link_libraries(kinovector_core PUBLIC ${LIBPQ_LIBRARY})
    target_compile_definitions(kinovector_core PUBLIC KINOVECTOR_WITH_POSTGRES=1)
endif()

# --- CLI -----------------------------------------------------------------
add_executable(kinovector_cli src/main.cpp)
target_link_libraries(kinovector_cli PRIVATE kinovector_core)

# --- Тесты ---------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
    find_package(GTest QUIET)
    if(NOT GTest_FOUND)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(GTEST QUIET gtest_main)
        endif()
    endif()

    if(GTest_FOUND OR GTEST_FOUND)
        enable_testing()

        add_executable(kinovector_tests tests/test_core.cpp tests/test_postgres.cpp)
        target_link_libraries(kinovector_tests PRIVATE kinovector_core)
        target_compile_definitions(kinovector_tests PRIVATE
            KINOVECTOR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        if(GTest_FOUND)
            target_link_libraries(kinovector_tests PRIVATE GTest::gtest_main)
        else()
            target_include_directories(kinovector_tests PRIVATE ${GTEST_INCLUDE_DIRS})
            target_link_libraries(kinovector_tests PRIVATE ${GTEST_LIBRARIES})
        endif()

        include(GoogleTest)
        gtest_discover_tests(kinovector_tests)
    else()
        message(WARNING "GoogleTest не найден: модульные тесты не будут собраны")
    endif()
endif()
