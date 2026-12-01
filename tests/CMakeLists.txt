find_package(${QT} REQUIRED COMPONENTS Test)

file(GLOB AVIONIX_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tst_*.cpp)
foreach(test_src ${AVIONIX_TESTS})
    get_filename_component(test_name ${test_src} NAME_WE)
    add_executable(${test_name} ${test_src})
    target_link_libraries(${test_name} PRIVATE avionix_core ${QT}::Test)
    target_compile_definitions(${test_name} PRIVATE
        AVIONIX_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()

# tst_themes exercises the widgets-side ThemeManager and the compiled-in qss resources.
if(TARGET tst_themes)
    target_sources(tst_themes PRIVATE ${SRC}/thememanager.cpp ${SRC}/thememanager.h ${SRC}/resources.qrc)
    target_link_libraries(tst_themes PRIVATE ${QT}::Widgets)
endif()
