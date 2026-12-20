cmake_minimum_required(VERSION 3.19)
project(DrawGuess LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

qt_standard_project_setup()

qt_add_executable(DrawGuess
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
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

install(TARGETS DrawGuess
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET DrawGuess
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
