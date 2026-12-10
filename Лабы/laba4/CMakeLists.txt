cmake_minimum_required(VERSION 3.16)
project(AdaptiveForm LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(AdaptiveForm
    main.cpp
    adaptivefield.cpp adaptivefield.h
    formwindow.cpp formwindow.h
)

target_compile_features(AdaptiveForm PRIVATE cxx_std_17)
target_link_libraries(AdaptiveForm PRIVATE Qt6::Widgets)
