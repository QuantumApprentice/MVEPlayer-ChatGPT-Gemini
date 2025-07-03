cmake_minimum_required(VERSION 3.25)
project(MVEPlayer)

set(CMAKE_CXX_STANDARD 17)

set(EXE_NAME "QMVEPlayer")
add_executable(${EXE_NAME})

target_sources(
    ${EXE_NAME} PRIVATE
    main.cpp
    VideoBuffer.cpp
    MVEOpcode.cpp
    MVEFile.cpp
    MVEFile.h
)