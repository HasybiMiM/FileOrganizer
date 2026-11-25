cmake_minimum_required(VERSION 3.16)

project(FileOrganizer)

set(CMAKE_CXX_STANDARD 17)

file(GLOB_RECURSE SOURCES
    "${CMAKE_SOURCE_DIR}/src/*.cpp"
)

add_executable(organizer ${SOURCES})

target_include_directories(organizer PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)