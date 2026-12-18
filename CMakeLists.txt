cmake_minimum_required(VERSION 3.15)
project(BusSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(BusSystem
    main.cpp
    Database.cpp
    StationAPI.cpp
    LineAPI.cpp
    Route.cpp
    RecordAPI.cpp
    UserAPI.cpp
)

if(MSVC)
    target_compile_options(BusSystem PRIVATE /utf-8)
endif()
