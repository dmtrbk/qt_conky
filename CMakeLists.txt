cmake_minimum_required(VERSION 3.21)
project(gotham-desk VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Network Concurrent)
qt_standard_project_setup(REQUIRES 6.4)

qt_add_executable(gotham-desk
    src/main.cpp
    src/configstore.cpp
    src/configstore.h
    src/statsampler.cpp
    src/statsampler.h
    src/weatherclient.cpp
    src/weatherclient.h
    src/mailclient.cpp
    src/mailclient.h
    src/deskmodel.cpp
    src/deskmodel.h
    src/x11desktop.cpp
    src/x11desktop.h
    src/formatutil.h
)

set(QML_FILES
    qml/Main.qml
    qml/T.qml
    qml/Sparkline.qml
    qml/WeatherIcon.qml
    qml/Section.qml
    qml/LeftColumn.qml
    qml/RightColumn.qml
    qml/SettingsWindow.qml
)
foreach(qml_file IN LISTS QML_FILES)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

qt_add_qml_module(gotham-desk
    URI GothamDesk
    VERSION 1.0
    QML_FILES ${QML_FILES}
)

target_include_directories(gotham-desk PRIVATE src)
target_link_libraries(gotham-desk PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
    Qt6::Concurrent
)

find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED xcb xcb-ewmh)
target_include_directories(gotham-desk PRIVATE ${XCB_INCLUDE_DIRS})
target_link_libraries(gotham-desk PRIVATE ${XCB_LIBRARIES})
target_compile_definitions(gotham-desk PRIVATE GOTHAM_HAVE_XCB)
