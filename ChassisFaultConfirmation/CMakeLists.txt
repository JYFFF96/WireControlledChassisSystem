cmake_minimum_required(VERSION 3.16)

project(ChassisFaultConfirmation VERSION 0.1 LANGUAGES CXX)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/output)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 Qml Xml SerialPort Network Core)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(appChassisFaultConfirmation
    main.cpp
    appconfig.h appconfig.cpp
    backend.h backend.cpp
    serialmanager.h serialmanager.cpp
    wifimanager.h wifimanager.cpp
    transporthub.h transporthub.cpp
)

qt_add_qml_module(appChassisFaultConfirmation
    URI ChassisFaultConfirmation
    VERSION 1.0
    QML_FILES
        Main.qml
        ResultPage.qml
        FaultPage.qml
        SwitchTile.qml
        ConnectionPage.qml
        LogPage.qml
    RESOURCES images/logo.ico
)

qt_add_resources(appChassisFaultConfirmation "controls_conf"
    PREFIX "/"
    FILES qtquickcontrols2.conf
)

qt_add_resources(appChassisFaultConfirmation "images"
    PREFIX "/images"
    BASE "images"
)

set_target_properties(appChassisFaultConfirmation PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appChassisFaultConfirmation
    PRIVATE Qt6::Core Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Xml Qt6::SerialPort Qt6::Network
)

if (WIN32 AND NOT ANDROID)
    target_sources(appChassisFaultConfirmation PRIVATE ${CMAKE_SOURCE_DIR}/logo.rc)
endif()

add_custom_command(TARGET appChassisFaultConfirmation POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/config
        $<TARGET_FILE_DIR:appChassisFaultConfirmation>/config
)

include(GNUInstallDirs)
install(TARGETS appChassisFaultConfirmation
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
