include(FetchContent)

# GTest pinned by URL + hash, fetched at configure time: hermetic and
# identical on every developer machine and in CI, with no dependency on a
# system libgtest-dev that varies between distro releases.
FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz
    URL_HASH SHA256=8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE) # keep the MSVC runtime consistent
FetchContent_MakeAvailable(googletest)

find_package(Qt6 REQUIRED COMPONENTS Test)

add_executable(cluster_tests
    test_frame_decoder.cpp
    test_main.cpp
    test_udp_receiver.cpp
    test_vehicle_data.cpp
    test_warning_manager.cpp
)

target_link_libraries(cluster_tests PRIVATE
    cluster_backend
    cluster_comm
    cluster_warnings
    GTest::gtest
    Qt6::Test
)

include(GoogleTest)
gtest_discover_tests(cluster_tests)
