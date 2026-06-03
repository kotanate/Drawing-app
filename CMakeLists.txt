cmake_minimum_required(VERSION 3.16)

project(DrawingApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Автоматическая обработка moc, rcc и ui файлов
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)      # ← Это очень важно для .qrc
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
)

set(PROJECT_SOURCES
    main.cpp
    mainwindow.cpp
    mainwindow.h
    scribblearea.cpp
    scribblearea.h
    resources.qrc
)

qt_add_executable(DrawingApp
    ${PROJECT_SOURCES}
)

target_link_libraries(DrawingApp PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

# Для Windows — чтобы запускался как обычное приложение (без консоли)
if(WIN32)
    set_target_properties(DrawingApp PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()