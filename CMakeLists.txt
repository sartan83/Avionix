cmake_minimum_required(VERSION 3.16)

project(Avionix VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(AVIONIX_BUILD_TESTS "Build unit tests" ON)
set(AVIONIX_QT_MAJOR "6" CACHE STRING "Qt major version to build against (6, or 5 as a fallback)")
set_property(CACHE AVIONIX_QT_MAJOR PROPERTY STRINGS 6 5)

set(QT_VERSION_MAJOR ${AVIONIX_QT_MAJOR})
set(QT Qt${QT_VERSION_MAJOR})
find_package(${QT} REQUIRED COMPONENTS Core Gui Widgets SerialPort PrintSupport)
find_package(${QT} QUIET OPTIONAL_COMPONENTS WebSockets)
message(STATUS "Building Avionix against Qt ${${QT}_VERSION}")

# qt_standard_project_setup() exists from Qt 6.3; Ubuntu 22.04 ships 6.2.
if(COMMAND qt_standard_project_setup)
    qt_standard_project_setup()
else()
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC ON)
    include(GNUInstallDirs)
endif()
set(CMAKE_AUTORCC ON)

# ---------------------------------------------------------------------------
# Strict deprecation policy for our own (non-vendored QCustomPlot) code.
# ---------------------------------------------------------------------------
if(QT_VERSION_MAJOR EQUAL 6)
    set(_avionix_werror_default ON)
else()
    set(_avionix_werror_default OFF)
endif()
option(AVIONIX_WERROR_DEPRECATED "Treat Qt deprecation warnings as errors in Avionix code"
       ${_avionix_werror_default})

function(avionix_strict_target target)
    target_compile_definitions(${target} PRIVATE
        QT_DEPRECATED_WARNINGS QT_DISABLE_DEPRECATED_BEFORE=0x050F00)
    if(MSVC)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
        target_compile_options(${target} PRIVATE /W3 /Zc:__cplusplus /permissive-)
        if(AVIONIX_WERROR_DEPRECATED)
            target_compile_options(${target} PRIVATE /we4996)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wdeprecated-declarations)
        if(AVIONIX_WERROR_DEPRECATED)
            target_compile_options(${target} PRIVATE -Werror=deprecated-declarations)
        endif()
    endif()
endfunction()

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
avionix_strict_target(avionix_core)

# ---------------------------------------------------------------------------
# FlatTabWidget (vendored, GPLv3)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE FLATTABWIDGET_SOURCES CONFIGURE_DEPENDS
    ${SRC}/FlatTabWidget/*.cpp ${SRC}/FlatTabWidget/*.h ${SRC}/FlatTabWidget/*.ui)
add_library(flattabwidget STATIC ${FLATTABWIDGET_SOURCES})
target_include_directories(flattabwidget PUBLIC ${SRC}/FlatTabWidget)
target_link_libraries(flattabwidget PUBLIC ${QT}::Widgets)
avionix_strict_target(flattabwidget)

# ---------------------------------------------------------------------------
# QCustomPlot 2.1.1 (vendored, GPLv3, unmodified upstream sources)
# ---------------------------------------------------------------------------
add_library(qcustomplot STATIC ${SRC}/qcustomplot.cpp ${SRC}/qcustomplot.h)
target_include_directories(qcustomplot PUBLIC ${SRC})
target_link_libraries(qcustomplot PUBLIC ${QT}::Widgets ${QT}::PrintSupport)
# Upstream still uses APIs deprecated in Qt 5.15 (e.g. QPainter::HighQualityAntialiasing).
if(MSVC)
    target_compile_options(qcustomplot PRIVATE /wd4996)
else()
    target_compile_options(qcustomplot PRIVATE -Wno-deprecated-declarations)
endif()

# ---------------------------------------------------------------------------
# Avionix application
# ---------------------------------------------------------------------------
set(AVIONIX_APP_SOURCES
    ${SRC}/main.cpp
    ${SRC}/mainwindow.cpp ${SRC}/mainwindow.h ${SRC}/mainwindow.ui
    ${SRC}/gaugewidget.cpp ${SRC}/gaugewidget.h
    ${SRC}/sensorerrordelegate.cpp ${SRC}/sensorerrordelegate.h
    ${SRC}/sensorerrortable.cpp ${SRC}/sensorerrortable.h ${SRC}/sensorerrortable.ui
    ${SRC}/settingsdialog.cpp ${SRC}/settingsdialog.h ${SRC}/settingsdialog.ui
    ${SRC}/thememanager.cpp ${SRC}/thememanager.h
    ${SRC}/ui/gaugepanel.cpp ${SRC}/ui/gaugepanel.h ${SRC}/ui/gaugepanel.ui
    ${SRC}/ui/plotpanel.cpp ${SRC}/ui/plotpanel.h
    ${SRC}/resources.qrc
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_add_executable(Avionix ${AVIONIX_APP_SOURCES})
else()
    add_executable(Avionix ${AVIONIX_APP_SOURCES})
endif()
set_target_properties(Avionix PROPERTIES WIN32_EXECUTABLE ON MACOSX_BUNDLE ON)
target_include_directories(Avionix PRIVATE ${SRC})
target_compile_definitions(Avionix PRIVATE AVIONIX_VERSION="${PROJECT_VERSION}")
target_link_libraries(Avionix PRIVATE
    avionix_core flattabwidget qcustomplot
    ${QT}::Core ${QT}::Gui ${QT}::Widgets ${QT}::SerialPort ${QT}::PrintSupport)
avionix_strict_target(Avionix)

# ---------------------------------------------------------------------------
# Install. On Windows the install tree is self-contained (windeployqt + MSVC
# runtime): `cmake --install build --prefix dist` gives a runnable folder.
# ---------------------------------------------------------------------------
if(WIN32)
    install(TARGETS Avionix RUNTIME DESTINATION .)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
    include(InstallRequiredSystemLibraries)

    get_target_property(_qmake_location ${QT}::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_location}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")
    if(WINDEPLOYQT_EXECUTABLE)
        install(CODE "
            execute_process(
                COMMAND \"${WINDEPLOYQT_EXECUTABLE}\" --release --no-translations
                        --no-compiler-runtime \"\${CMAKE_INSTALL_PREFIX}/Avionix.exe\"
                RESULT_VARIABLE _windeployqt_result)
            if(NOT _windeployqt_result EQUAL 0)
                message(FATAL_ERROR \"windeployqt failed: \${_windeployqt_result}\")
            endif()
        ")
    else()
        message(WARNING "windeployqt not found; the install tree will lack Qt DLLs")
    endif()
else()
    install(TARGETS Avionix
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        BUNDLE DESTINATION .)
endif()

# ---------------------------------------------------------------------------
# Tests: every tests/tst_*.cpp becomes a QtTest executable registered in CTest
# ---------------------------------------------------------------------------
if(AVIONIX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)

    # tst_resources needs Widgets, ThemeManager and the application resources (resources.qrc).
    if(TARGET tst_resources)
        target_sources(tst_resources PRIVATE
            ${SRC}/thememanager.cpp ${SRC}/thememanager.h ${SRC}/resources.qrc)
        set_target_properties(tst_resources PROPERTIES AUTORCC ON)
        target_link_libraries(tst_resources PRIVATE ${QT}::Gui ${QT}::Widgets)
        avionix_strict_target(tst_resources)
    endif()
endif()
