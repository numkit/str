cmake_minimum_required(VERSION 3.20)
project(numkit_str VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(NUMKIT_WITH_SIMD "Enable Google Highway SIMD acceleration" ON)
option(NUMKIT_WITH_THREADS "Enable multi-threaded parallel execution" ON)
option(NUMKIT_BUILD_TESTS "Build GoogleTest suite" ON)
option(NUMKIT_STR_BUILD_TESTS "Build numkit_str C++ unit tests" ON)

include(FetchContent)

foreach(_keel_pair
    "KEEL:keel"
    "KEEL_REGEX:regex"
)
    string(REPLACE ":" ";" _keel_parts "${_keel_pair}")
    list(GET _keel_parts 0 _keel_var)
    list(GET _keel_parts 1 _keel_dir)
    if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_${_keel_var})
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../../keelcpp/${_keel_dir}/CMakeLists.txt")
            set(FETCHCONTENT_SOURCE_DIR_${_keel_var}
                "${CMAKE_CURRENT_SOURCE_DIR}/../../../../keelcpp/${_keel_dir}" CACHE PATH "")
        elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../keelcpp/${_keel_dir}/CMakeLists.txt")
            set(FETCHCONTENT_SOURCE_DIR_${_keel_var}
                "${CMAKE_CURRENT_SOURCE_DIR}/../../../keelcpp/${_keel_dir}" CACHE PATH "")
        elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../keelcpp/${_keel_dir}/CMakeLists.txt")
            set(FETCHCONTENT_SOURCE_DIR_${_keel_var}
                "${CMAKE_CURRENT_SOURCE_DIR}/../../keelcpp/${_keel_dir}" CACHE PATH "")
        endif()
    endif()
endforeach()

if(NOT TARGET numkit_value)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../value/CMakeLists.txt")
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../value" _deps/numkit_value)
    else()
        FetchContent_Declare(
            numkit_value
            GIT_REPOSITORY https://github.com/numkit/value.git
            GIT_TAG main
        )
        FetchContent_MakeAvailable(numkit_value)
    endif()
endif()

if(NOT TARGET numkit_sys)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../sys/CMakeLists.txt")
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../sys" _deps/numkit_sys)
    else()
        FetchContent_Declare(
            numkit_sys
            GIT_REPOSITORY https://github.com/numkit/sys.git
            GIT_TAG main
        )
        FetchContent_MakeAvailable(numkit_sys)
    endif()
endif()

set(KEEL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(KEEL_REGEX_BUILD_TESTS OFF CACHE BOOL "" FORCE)

if(NOT TARGET keel::keel)
    find_package(keel QUIET CONFIG)
endif()
if(NOT TARGET keel::keel)
    FetchContent_Declare(keel GIT_REPOSITORY https://github.com/keelcpp/keel.git GIT_TAG 9fca13f46feece480aee6e5325fdb56726d644b5)
    FetchContent_MakeAvailable(keel)
endif()

if(NOT TARGET keel::regex)
    find_package(keel_regex QUIET CONFIG)
    if(TARGET keel::keel_regex AND NOT TARGET keel::regex)
        add_library(keel::regex ALIAS keel::keel_regex)
    endif()
endif()
if(NOT TARGET keel::regex)
    FetchContent_Declare(keel_regex GIT_REPOSITORY https://github.com/keelcpp/regex.git GIT_TAG 2c31fc8c67af1dd79b712b08558242c82cde08d4)
    FetchContent_MakeAvailable(keel_regex)
endif()

add_library(numkit_str STATIC
    src/str_cmp_pred.cpp
    src/str_classify.cpp
    src/str_join_split.cpp
    src/str_split_join.cpp
    src/str_edit.cpp
    src/str_search_replace.cpp
    src/str_between.cpp
    src/str_num_fmt.cpp
    src/str_mat_compose.cpp
    src/str_conv.cpp
    src/str_base_hex.cpp
    src/str_regex.cpp
    src/str_regex_replace.cpp
    src/module.cpp
)
add_library(numkit::str ALIAS numkit_str)

target_compile_definitions(numkit_str PUBLIC NUMKIT_STR_STATIC=1)

target_include_directories(numkit_str
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(numkit_str
    PUBLIC
        numkit_value
        numkit_sys
    PRIVATE
        keel::keel
        keel::regex
)

if(MSVC)
    target_compile_options(numkit_str PRIVATE /W4 /MP /bigobj)
else()
    target_compile_options(numkit_str PRIVATE -Wall -Wextra -fPIC)
endif()

if(NUMKIT_STR_BUILD_TESTS AND NUMKIT_BUILD_TESTS)
    enable_testing()
    if(NOT TARGET GTest::gtest_main)
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.14.0
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(numkit_str_test tests/cpp_api_test.cpp)
    target_link_libraries(numkit_str_test PRIVATE numkit_str GTest::gtest_main)
    if(MSVC)
        target_compile_options(numkit_str_test PRIVATE /W4 /MP /bigobj)
    endif()
    add_test(NAME numkit_str_test COMMAND numkit_str_test)
endif()
