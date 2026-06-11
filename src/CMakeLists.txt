add_subdirectory(comm)
add_subdirectory(backend)

qt_add_executable(instrument_cluster
    main.cpp
)

# cluster_uiplugin is the static QML module from qml/; linking the plugin
# target registers the Cluster.Ui types automatically at startup.
target_link_libraries(instrument_cluster PRIVATE
    cluster_backend
    cluster_comm
    cluster_uiplugin
    cluster_warnings
    Qt6::Quick
)
