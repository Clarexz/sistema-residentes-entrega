find_package(GTest CONFIG REQUIRED)

add_executable(sr_tests
    test_comun.cpp
    test_contrato.cpp
    test_mock.cpp
    test_permisos.cpp
    test_seguimiento.cpp
)
# Las pruebas de utilidades internas (sha256, validación) necesitan core/src.
target_include_directories(sr_tests PRIVATE ${PROJECT_SOURCE_DIR}/core/src)
target_link_libraries(sr_tests PRIVATE sr::core GTest::gtest GTest::gtest_main)
if(MSVC)
    target_compile_options(sr_tests PRIVATE /utf-8)
endif()

# Pruebas de MySql*: solo si se compilaron (se saltan solas si no hay servidor).
if(SR_CON_MYSQL)
    target_sources(sr_tests PRIVATE
        test_mysql_alumnos.cpp
        test_mysql_asesores.cpp
        test_mysql_busqueda.cpp
        test_mysql_demostracion.cpp
        test_mysql_documentos.cpp
        test_mysql_evaluaciones.cpp
        test_mysql_instalacion.cpp
        test_mysql_panel.cpp
        test_mysql_proyectos.cpp
        test_mysql_reportes.cpp
        test_mysql_residencias.cpp
        test_mysql_respaldo.cpp
        test_mysql_usuarios.cpp
    )
endif()
target_compile_definitions(sr_tests PRIVATE SR_RAIZ_REPO="${PROJECT_SOURCE_DIR}")

include(GoogleTest)
gtest_discover_tests(sr_tests)
