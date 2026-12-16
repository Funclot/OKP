cmake_minimum_required(VERSION 3.16)
project(DeployDemo VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.3 REQUIRED COMPONENTS Core Gui Widgets Sql Network Svg)
qt_standard_project_setup()
qt_add_executable(DeployDemo WIN32 MACOSX_BUNDLE main.cpp aboutdialog.ui)
target_link_libraries(DeployDemo PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Sql Qt6::Network Qt6::Svg)
qt_add_resources(DeployDemo app_files PREFIX "/" FILES icons/app.svg text/about.txt)
include(GNUInstallDirs)
install(TARGETS DeployDemo BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
qt_generate_deploy_app_script(TARGET DeployDemo OUTPUT_SCRIPT deploy_script NO_UNSUPPORTED_PLATFORM_ERROR)
install(SCRIPT ${deploy_script})

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Some distribution Qt packages don't list plugins in the deploy manifest.
    function(install_qt_plugin plugin type)
        find_package(Qt6${plugin} CONFIG QUIET
            PATHS "${Qt6Gui_DIR}" "${Qt6Sql_DIR}" "${Qt6Network_DIR}" "${Qt6Svg_DIR}"
            NO_DEFAULT_PATH)
        if(TARGET Qt6::${plugin})
            install(FILES "$<TARGET_FILE:Qt6::${plugin}>" DESTINATION "plugins/${type}")
        endif()
    endfunction()
    install_qt_plugin(QOffscreenIntegrationPlugin platforms)
    install_qt_plugin(QXcbIntegrationPlugin platforms)
    install_qt_plugin(QXcbGlxIntegrationPlugin xcbglintegrations)
    install_qt_plugin(QXcbEglIntegrationPlugin xcbglintegrations)
    install_qt_plugin(QSQLiteDriverPlugin sqldrivers)
    install_qt_plugin(QSvgPlugin imageformats)
    install_qt_plugin(QSvgIconPlugin iconengines)
    install_qt_plugin(QTlsBackendOpenSSLPlugin tls)
    target_link_options(DeployDemo PRIVATE "LINKER:--disable-new-dtags")
    install(CODE [[
        file(GLOB qt_extra_libs
             "$<TARGET_FILE_DIR:Qt6::Core>/libQt6DBus.so.6*"
             "$<TARGET_FILE_DIR:Qt6::Core>/libQt6XcbQpa.so.6*")
        if(qt_extra_libs)
            file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib"
                 TYPE SHARED_LIBRARY FILES ${qt_extra_libs})
        endif()
    ]])
endif()
