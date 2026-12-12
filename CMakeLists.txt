cmake_minimum_required(VERSION 3.16)
project(Aerio VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia MultimediaWidgets)

qt_add_executable(Aerio MANUAL_FINALIZATION
    main.cpp
    mainwindow.h mainwindow.cpp
    DataStructures.h
    Models.h
    Itinerary.h
    FlightNetwork.h FlightNetwork.cpp
    BookingSystem.h BookingSystem.cpp
    HotelSystem.h HotelSystem.cpp
)

# puts the intro video inside the app (path inside the app: ":/aerio_intro.mp4")
qt_add_resources(Aerio "assets" PREFIX "/" FILES aerio_intro.mp4)

target_link_libraries(Aerio PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::MultimediaWidgets)

set_target_properties(Aerio PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

qt_finalize_executable(Aerio)
