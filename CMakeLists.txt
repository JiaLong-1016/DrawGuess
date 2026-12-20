cmake_minimum_required(VERSION 3.19)
project(DrawGuess LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

qt_standard_project_setup()

qt_add_executable(DrawGuess
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    Protocol.h
    PacketCodec.h
    PacketCodec.cpp
    CanvasWidget.h
    CanvasWidget.cpp
    GameServer.h
    GameServer.cpp
    NetworkClient.h
    NetworkClient.cpp
)

target_link_libraries(DrawGuess
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Network
)
