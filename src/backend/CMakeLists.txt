qt_add_library(cluster_backend STATIC
    VehicleData.cpp
    VehicleData.h
    WarningManager.cpp
    WarningManager.h
)

target_include_directories(cluster_backend PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

target_link_libraries(cluster_backend
    PUBLIC Qt6::Core cluster_comm
    PRIVATE cluster_warnings
)
