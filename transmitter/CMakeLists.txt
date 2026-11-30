cmake_minimum_required(VERSION 3.16)

project(transmitter VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Quick Location Positioning)

qt_standard_project_setup(REQUIRES 6.10)

# Content of downloaded design from Figma to Qt or similar
if (EXISTS "${CMAKE_CURRENT_LIST_DIR}/importedcontent/CMakeLists.txt")
    add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/importedcontent)
endif()

qt_add_executable(apptransmitter
    src/main.cpp
)

qt_add_qml_module(apptransmitter
    URI transmitter
    QML_FILES
        qml/Main.qml
        qml/NumField.qml
        qml/PortField.qml
        qml/CoverageOverlay.qml
        qml/MapMarker.qml
        qml/Hata.js
    SOURCES
        src/packet.h
        src/simulator.h src/simulator.cpp
        src/stream.h src/stream.cpp
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(apptransmitter PROPERTIES
    #    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.apptransmitter
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_include_directories(apptransmitter PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(apptransmitter
    PRIVATE
        Qt6::Quick
        Qt6::Location
        Qt6::Positioning
)

install(TARGETS apptransmitter
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)