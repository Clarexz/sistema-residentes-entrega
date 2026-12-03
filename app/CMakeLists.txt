# Interfaz: Qt 6 Widgets (Said). Nunca escribe SQL: todo pasa por sr/api.h.
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Svg)
qt_standard_project_setup()

qt_add_executable(SistemaResidentes WIN32
    main.cpp
    Conversion.h
    nucleo/Contexto.h
    nucleo/Estilo.h
    nucleo/Estilo.cpp
    nucleo/Iconos.h
    nucleo/Iconos.cpp
    nucleo/PruebaFlujos.h
    nucleo/PruebaFlujos.cpp
    nucleo/VentanaPrincipal.h
    nucleo/VentanaPrincipal.cpp
    widgets/Widgets.h
    widgets/Widgets.cpp
    widgets/Buscador.h
    widgets/Buscador.cpp
    widgets/Formulario.h
    widgets/Formulario.cpp
    pantallas/PantallaBase.h
    pantallas/PantallaBase.cpp
    pantallas/login/PantallaLogin.h
    pantallas/login/PantallaLogin.cpp
    pantallas/inicio/PantallaInicio.h
    pantallas/inicio/PantallaInicio.cpp
    pantallas/seguimiento/SiguientePaso.h
    pantallas/seguimiento/SiguientePaso.cpp
    pantallas/seguimiento/PantallaSeguimiento.h
    pantallas/seguimiento/PantallaSeguimiento.cpp
    pantallas/catalogos/PantallaCatalogo.h
    pantallas/catalogos/PantallaCatalogo.cpp
    pantallas/catalogos/PantallaEstudiantes.h
    pantallas/catalogos/PantallaEstudiantes.cpp
    pantallas/catalogos/PantallaBanco.h
    pantallas/catalogos/PantallaBanco.cpp
    pantallas/catalogos/PantallaAsesores.h
    pantallas/catalogos/PantallaAsesores.cpp
    pantallas/catalogos/PantallaUsuarios.h
    pantallas/catalogos/PantallaUsuarios.cpp
    pantallas/fechas/PantallaFechas.h
    pantallas/fechas/PantallaFechas.cpp
    pantallas/reportes/PantallaReportes.h
    pantallas/reportes/PantallaReportes.cpp
)

# Fuentes, íconos Lucide y la hoja de estilo van dentro del .exe (prefijo ":/").
file(GLOB SR_FUENTES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} recursos/fuentes/*.ttf)
file(GLOB SR_ICONOS  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} recursos/iconos/*.svg)
qt_add_resources(SistemaResidentes "recursos"
    PREFIX "/"
    BASE recursos
    FILES ${SR_FUENTES} ${SR_ICONOS} recursos/estilo/claro.qss
)

target_include_directories(SistemaResidentes PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(SistemaResidentes PRIVATE sr::core Qt6::Widgets Qt6::Svg)

if(MSVC)
    target_compile_options(SistemaResidentes PRIVATE /W4 /utf-8)
endif()

# Para correrlo desde Visual Studio sin copiar DLL a mano.
if(WIN32)
    add_custom_command(TARGET SistemaResidentes POST_BUILD
        COMMAND Qt6::windeployqt --no-translations --no-system-d3d-compiler --no-opengl-sw
                $<TARGET_FILE:SistemaResidentes>
        COMMENT "Copiando las DLL de Qt junto al ejecutable")
endif()
