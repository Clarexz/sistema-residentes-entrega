cmake_minimum_required(VERSION 3.24)

project(SistemaResidentes VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SR_BUILD_TESTS "Compilar las pruebas del backend (GoogleTest)" ON)
option(SR_BUILD_APP "Compilar la interfaz Qt (requiere Qt 6)" ON)

add_subdirectory(core)

if(SR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# La interfaz se agrega cuando exista app/CMakeLists.txt (fase 0, Said).
if(SR_BUILD_APP AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/app/CMakeLists.txt)
    add_subdirectory(app)
endif()
