cmake_minimum_required(VERSION 3.16)
project(FileOrganizer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---------------------------------------------------------------------
# Opsi
#   -DUSE_MYSQL=ON                    aktifkan dukungan MySQL/MariaDB
#   -DMYSQL_ROOT=C:/msys64/mingw64    folder MariaDB (Windows/MSYS2). Linux, macOS, Termux: biasanya tidak perlu
# ---------------------------------------------------------------------
option(USE_MYSQL "Aktifkan dukungan MySQL/MariaDB" OFF)
if(WIN32)
    set(_mysql_default_root "C:/msys64/mingw64")
else()
    set(_mysql_default_root "")
endif()
set(MYSQL_ROOT "${_mysql_default_root}" CACHE PATH
    "Folder instalasi MariaDB client (kosong = cari otomatis di lokasi umum)")

# ---------------------------------------------------------------------
# Program utama
# ---------------------------------------------------------------------
set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")

add_executable(file_organizer
    ${SRC_DIR}/main.cpp
    ${SRC_DIR}/Scanner/Scanner.cpp
    ${SRC_DIR}/Classifier/Classifier.cpp
    ${SRC_DIR}/Mover/Mover.cpp
    ${SRC_DIR}/Logger/Logger.cpp
    ${SRC_DIR}/ConfigParser/ConfigParser.cpp
    ${SRC_DIR}/Organizer/Organizer.cpp
    ${SRC_DIR}/Undo/Undo.cpp
)

# Kumpulkan semua folder yang berisi header, apa pun susunan subfoldernya
file(GLOB_RECURSE ALL_HEADERS CONFIGURE_DEPENDS "${SRC_DIR}/*.hpp" "${SRC_DIR}/*.h")
set(INCLUDE_DIRS ${SRC_DIR})
foreach(h ${ALL_HEADERS})
    get_filename_component(d "${h}" DIRECTORY)
    list(APPEND INCLUDE_DIRS "${d}")
endforeach()
list(REMOVE_DUPLICATES INCLUDE_DIRS)
target_include_directories(file_organizer PRIVATE ${INCLUDE_DIRS})

if(MSVC)
    target_compile_options(file_organizer PRIVATE /W4 /utf-8)
else()
    target_compile_options(file_organizer PRIVATE -Wall -Wextra -Wpedantic)
endif()

# GCC lama (< 9) butuh stdc++fs untuk <filesystem>
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    target_link_libraries(file_organizer PRIVATE stdc++fs)
endif()

# Salin folder config/ ke samping .exe
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/config")
    add_custom_command(TARGET file_organizer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/config"
                "$<TARGET_FILE_DIR:file_organizer>/config")
endif()

# ---------------------------------------------------------------------
# MySQL / MariaDB (opsional)
# ---------------------------------------------------------------------
if(USE_MYSQL)
    # Lokasi pencarian: MYSQL_ROOT (bila diisi) + lokasi umum Linux, macOS (Homebrew), dan Termux
    set(_mysql_roots)
    if(MYSQL_ROOT)
        list(APPEND _mysql_roots "${MYSQL_ROOT}")
    endif()
    list(APPEND _mysql_roots /opt/homebrew /usr/local /usr /data/data/com.termux/files/usr)

    find_path(MYSQL_INCLUDE_DIR mysql.h
        HINTS ${_mysql_roots}
        PATH_SUFFIXES include/mariadb include/mysql include)

    find_library(MYSQL_LIBRARY
        NAMES mariadb libmariadb mysqlclient libmysql
        HINTS ${_mysql_roots}
        PATH_SUFFIXES lib/mariadb lib lib64 lib/x86_64-linux-gnu lib/aarch64-linux-gnu)

    if(NOT MYSQL_INCLUDE_DIR OR NOT MYSQL_LIBRARY)
        message(FATAL_ERROR
            "mysql.h atau library MySQL/MariaDB tidak ditemukan.\n"
            "Periksa -DMYSQL_ROOT=... (sekarang: ${MYSQL_ROOT}).")
    endif()

    message(STATUS "MySQL include : ${MYSQL_INCLUDE_DIR}")
    message(STATUS "MySQL library : ${MYSQL_LIBRARY}")

    target_include_directories(file_organizer PRIVATE ${MYSQL_INCLUDE_DIR})
    target_link_libraries(file_organizer PRIVATE ${MYSQL_LIBRARY})
    target_compile_definitions(file_organizer PRIVATE USE_MYSQL)
    target_sources(file_organizer PRIVATE ${SRC_DIR}/Database/Database.cpp)

    # DLL (Windows): salin ke folder .exe
    set(MYSQL_DLL "")
    if(WIN32)
        find_file(MYSQL_DLL
            NAMES libmariadb.dll libmysql.dll
            HINTS "${MYSQL_ROOT}/bin" "${MYSQL_ROOT}/lib" "${MYSQL_ROOT}/lib/mariadb")
        if(NOT MYSQL_DLL)
            message(WARNING "DLL MySQL/MariaDB tidak ketemu; salin manual ke folder .exe.")
        endif()
    endif()

    # Fungsi pembantu: program tes koneksi berdiri sendiri
    function(add_db_tool name source)
        add_executable(${name} ${source})
        target_include_directories(${name} PRIVATE ${MYSQL_INCLUDE_DIR})
        target_link_libraries(${name} PRIVATE ${MYSQL_LIBRARY})
        if(WIN32 AND MYSQL_DLL)
            add_custom_command(TARGET ${name} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${MYSQL_DLL}" "$<TARGET_FILE_DIR:${name}>")
        endif()
    endfunction()

    # Setara: g++ koneksi.cpp -o koneksi.exe -lmariadb
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/koneksi.cpp")
        add_db_tool(koneksi koneksi.cpp)
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/db_test.cpp")
        add_db_tool(db_test tools/db_test.cpp)
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/db_crud_test.cpp")
        add_db_tool(db_crud_test tools/db_crud_test.cpp)
    endif()

    # Salin DLL juga ke program utama
    if(WIN32 AND MYSQL_DLL)
        add_custom_command(TARGET file_organizer POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MYSQL_DLL}" "$<TARGET_FILE_DIR:file_organizer>")
    endif()
endif()