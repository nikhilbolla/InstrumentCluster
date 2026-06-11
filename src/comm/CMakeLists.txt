qt_add_library(cluster_comm STATIC
    CanFrame.h
    FrameDecoder.cpp
    FrameDecoder.h
    UdpReceiver.cpp
    UdpReceiver.h
)

# Consumers include headers namespaced by layer: #include "comm/FrameDecoder.h"
target_include_directories(cluster_comm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

target_link_libraries(cluster_comm
    PUBLIC Qt6::Core Qt6::Network
    PRIVATE cluster_warnings
)
