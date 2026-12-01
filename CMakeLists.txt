cmake_minimum_required(VERSION 3.16)

project(Avionix VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

option(AVIONIX_BUILD_TESTS "Build unit tests" ON)
set(AVIONIX_QT_MAJOR "5" CACHE STRING "Qt major version to build against (5 or 6)")
set_property(CACHE AVIONIX_QT_MAJOR PROPERTY STRINGS 5 6)

set(QT_VERSION_MAJOR ${AVIONIX_QT_MAJOR})
set(QT Qt${QT_VERSION_MAJOR})
find_package(${QT} REQUIRED COMPONENTS Core Gui Widgets SerialPort PrintSupport)
find_package(${QT} QUIET OPTIONAL_COMPONENTS WebSockets)
message(STATUS "Building Avionix against Qt ${${QT}_VERSION}")

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(CMAKE_AUTOUIC_SEARCH_PATHS ${SRC} ${SRC}/FlatTabWidget)

# ---------------------------------------------------------------------------
# avionix_core: UI-free telemetry logic (parser, model, sources, logger, ...)
# Every src/core/*.cpp is picked up automatically.
# ---------------------------------------------------------------------------
file(GLOB AVIONIX_CORE_SOURCES CONFIGURE_DEPENDS ${SRC}/core/*.cpp ${SRC}/core/*.h)
add_library(avionix_core STATIC ${AVIONIX_CORE_SOURCES})
target_include_directories(avionix_core PUBLIC ${SRC} ${SRC}/core)
target_link_libraries(avionix_core PUBLIC ${QT}::Core ${QT}::SerialPort)
if(TARGET ${QT}::WebSockets)
    target_link_libraries(avionix_core PUBLIC ${QT}::WebSockets)
    target_compile_definitions(avionix_core PUBLIC AVIONIX_HAVE_WEBSOCKETS)
endif()
target_compile_definitions(avionix_core PUBLIC QT_DEPRECATED_WARNINGS)

# ---------------------------------------------------------------------------
# FlatTabWidget (vendored, GPLv3)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE FLATTABWIDGET_SOURCES CONFIGURE_DEPENDS
    ${SRC}/FlatTabWidget/*.cpp ${SRC}/FlatTabWidget/*.h ${SRC}/FlatTabWidget/*.ui)
add_library(flattabwidget STATIC ${FLATTABWIDGET_SOURCES})
target_include_directories(flattabwidget PUBLIC ${SRC}/FlatTabWidget)
target_link_libraries(flattabwidget PUBLIC ${QT}::Widgets)

# ---------------------------------------------------------------------------
# Avionix application
# ---------------------------------------------------------------------------
set(AVIONIX_APP_SOURCES
    ${SRC}/main.cpp
    ${SRC}/mainwindow.cpp ${SRC}/mainwindow.h ${SRC}/mainwindow.ui
    ${SRC}/gaugewidget.cpp ${SRC}/gaugewidget.h
    ${SRC}/qcustomplot.cpp ${SRC}/qcustomplot.h
    ${SRC}/sensorerrordelegate.cpp ${SRC}/sensorerrordelegate.h
    ${SRC}/sensorerrortable.cpp ${SRC}/sensorerrortable.h ${SRC}/sensorerrortable.ui
    ${SRC}/settingsdialog.cpp ${SRC}/settingsdialog.h ${SRC}/settingsdialog.ui
    ${SRC}/thememanager.cpp ${SRC}/thememanager.h
    ${SRC}/ui/gaugepanel.cpp ${SRC}/ui/gaugepanel.h ${SRC}/ui/gaugepanel.ui
    ${SRC}/ui/plotpanel.cpp ${SRC}/ui/plotpanel.h
    ${SRC}/resources.qrc
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_add_executable(Avionix WIN32 ${AVIONIX_APP_SOURCES})
else()
    add_executable(Avionix WIN32 ${AVIONIX_APP_SOURCES})
endif()
target_include_directories(Avionix PRIVATE ${SRC})
target_compile_definitions(Avionix PRIVATE AVIONIX_VERSION="${PROJECT_VERSION}")
target_link_libraries(Avionix PRIVATE
    avionix_core flattabwidget
    ${QT}::Core ${QT}::Gui ${QT}::Widgets ${QT}::SerialPort ${QT}::PrintSupport)

include(GNUInstallDirs)
install(TARGETS Avionix RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# ---------------------------------------------------------------------------
# Tests: every tests/tst_*.cpp becomes a QtTest executable registered in CTest
# ---------------------------------------------------------------------------
if(AVIONIX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
