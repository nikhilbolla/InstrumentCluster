# The UI is its own static QML module, mirroring the C++ layering: the app
# links the generated plugin target and the types register automatically.
# QML files live here exclusively — no business logic, bindings only.

if(QT_KNOWN_POLICY_QTP0004)
    # Qt 6.8+: generate qmldir files for the components/ and theme/ subdirs
    # so qmllint and qmlcachegen resolve types the same way the engine does.
    qt_policy(SET QTP0004 NEW)
endif()

set_source_files_properties(theme/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(cluster_ui
    STATIC
    URI Cluster.Ui
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    # Tooling expects the module's build output under its URI path.
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/Cluster/Ui
    QML_FILES
        Main.qml
        components/Gauge.qml
        components/GearIndicator.qml
        components/LevelBar.qml
        components/SignalLostOverlay.qml
        components/Telltale.qml
        theme/Theme.qml
    RESOURCES
        assets/icons/battery.svg
        assets/icons/check_engine.svg
        assets/icons/high_beam.svg
        assets/icons/low_fuel.svg
        assets/icons/seatbelt.svg
        assets/icons/turn.svg
)

target_link_libraries(cluster_ui PRIVATE Qt6::Quick)
