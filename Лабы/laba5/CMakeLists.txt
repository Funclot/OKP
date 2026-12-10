cmake_minimum_required(VERSION 3.21)
project(ShoppingList LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(ShoppingList WIN32
    main.cpp
    mainwindow.h mainwindow.cpp
    purchase_delegate.h purchase_delegate.cpp)
target_compile_features(ShoppingList PRIVATE cxx_std_17)
target_link_libraries(ShoppingList PRIVATE Qt6::Widgets)