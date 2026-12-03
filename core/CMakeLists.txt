# Backend: biblioteca nativa en C++20, sin Qt.
add_library(sr_core STATIC
    src/crear_backend.cpp
    src/permisos.cpp
    src/comun/config.cpp
    src/comun/seguimiento.cpp
    src/comun/sha256.cpp
    src/comun/texto.cpp
    src/comun/validacion.cpp
    src/mock/datos_mock.cpp
    src/mock/mock_personas.cpp
    src/mock/mock_seguimiento.cpp
    src/mock/mock_consulta.cpp
)
add_library(sr::core ALIAS sr_core)

target_include_directories(sr_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_features(sr_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(sr_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(sr_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# --- Servicios MySql* ---------------------------------------------------------
# Windows: Connector/C++ 9.x de vcpkg con la API jdbc (solo existe estática, por eso el
# triplet x64-windows-static-md). Linux: libmysqlcppconn-dev y libssl-dev del sistema.
option(SR_CON_MYSQL "Compilar los servicios MySql* (requiere Connector/C++ jdbc y OpenSSL)" ON)

if(SR_CON_MYSQL)
    find_package(OpenSSL QUIET)
    find_package(unofficial-mysql-connector-cpp CONFIG QUIET)
    if(TARGET unofficial::mysql-connector-cpp::connector-jdbc)
        set(SR_CONECTOR unofficial::mysql-connector-cpp::connector-jdbc)
    else()
        find_path(SR_CONECTOR_INCLUDE mysql_driver.h)
        find_library(SR_CONECTOR_LIB mysqlcppconn)
        if(SR_CONECTOR_INCLUDE AND SR_CONECTOR_LIB)
            set(SR_CONECTOR ${SR_CONECTOR_LIB})
            target_include_directories(sr_core PRIVATE ${SR_CONECTOR_INCLUDE})
        endif()
    endif()

    if(SR_CONECTOR AND OpenSSL_FOUND)
        target_sources(sr_core PRIVATE
            src/mysql/backend_mysql.cpp
            src/mysql/conexion.cpp
            src/mysql/contrasena.cpp
            src/mysql/instalacion.cpp
            src/mysql/respaldo.cpp
            src/mysql/mysql_alumnos.cpp
            src/mysql/mysql_asesores.cpp
            src/mysql/mysql_busqueda.cpp
            src/mysql/mysql_documentos.cpp
            src/mysql/mysql_evaluaciones.cpp
            src/mysql/mysql_panel.cpp
            src/mysql/mysql_proyectos.cpp
            src/mysql/mysql_reportes.cpp
            src/mysql/mysql_residencias.cpp
            src/mysql/mysql_usuarios.cpp
        )
        target_link_libraries(sr_core PUBLIC ${SR_CONECTOR} OpenSSL::Crypto)
        target_compile_definitions(sr_core PUBLIC SR_CON_MYSQL=1)
        message(STATUS "Servicios MySql*: sí (${SR_CONECTOR})")

        # Herramienta de instalación y mantenimiento de la base (la llama el instalador).
        add_executable(sr_base herramienta/sr_base.cpp)
        target_include_directories(sr_base PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(sr_base PRIVATE sr_core)
        if(MSVC)
            target_compile_options(sr_base PRIVATE /W4 /utf-8)
        endif()
    elseif(WIN32)
        message(FATAL_ERROR "No se encontró Connector/C++ con la API jdbc. Revisa vcpkg.json y "
                            "que el preset use el triplet x64-windows-static-md.")
    else()
        set(SR_CON_MYSQL OFF CACHE BOOL "" FORCE)
        message(WARNING "No se encontró Connector/C++ u OpenSSL: se compila solo el mock. "
                        "En Ubuntu: sudo apt install libmysqlcppconn-dev libssl-dev")
    endif()
endif()
