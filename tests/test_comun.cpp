// Utilidades compartidas por Mock* y MySql*.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "comun/sha256.h"
#include "comun/texto.h"
#include "comun/validacion.h"

using namespace sr::comun;

TEST(Sha256, VectoresDePruebaFips) {
    EXPECT_EQ(sha256(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(sha256("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    EXPECT_EQ(sha256(std::string(1000000, 'a')),
              "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST(Sha256, ArchivoIgualQueMemoria) {
    auto ruta = std::filesystem::temp_directory_path() / "sr_prueba_sha256.bin";
    std::string contenido(200000, '\0');
    for (size_t i = 0; i < contenido.size(); ++i) contenido[i] = static_cast<char>(i * 31);
    { std::ofstream(ruta, std::ios::binary) << contenido; }
    auto h = sha256Archivo(rutaAUtf8(ruta));
    ASSERT_TRUE(h.has_value());
    EXPECT_EQ(*h, sha256(contenido));
    std::filesystem::remove(ruta);
    EXPECT_FALSE(sha256Archivo(rutaAUtf8(ruta)).has_value());
}

TEST(Texto, NormalizaAcentosYMayusculas) {
    EXPECT_EQ(normalizar("Ángel MUÑOZ Pérez"), "angel munoz perez");
    EXPECT_TRUE(contiene("José Eduardo Ramírez", "ramirez"));
    EXPECT_TRUE(contiene("cualquier cosa", ""));
    EXPECT_FALSE(contiene("Ana", "luis"));
}

TEST(Texto, FechasIso) {
    EXPECT_TRUE(esFechaIso("2026-02-28"));
    EXPECT_TRUE(esFechaIso("2028-02-29"));
    EXPECT_FALSE(esFechaIso("2026-02-29"));
    EXPECT_FALSE(esFechaIso("2026-13-01"));
    EXPECT_FALSE(esFechaIso("28/11/2026"));
}

TEST(Texto, Correos) {
    EXPECT_TRUE(esCorreo("l21580123@reynosa.tecnm.mx"));
    EXPECT_FALSE(esCorreo("sin-arroba.mx"));
    EXPECT_FALSE(esCorreo("a@b"));
    EXPECT_FALSE(esCorreo("con espacio@x.mx"));
}

TEST(Validacion, CambiosDeEstado) {
    using E = sr::EstadoDoc;
    EXPECT_TRUE(validarCambioEstado(E::Entregado, E::EnRevision, "").empty());
    EXPECT_TRUE(validarCambioEstado(E::EnRevision, E::Completado, "").empty());
    EXPECT_FALSE(validarCambioEstado(E::EnRevision, E::ConCorrecciones, "").empty());
    EXPECT_TRUE(validarCambioEstado(E::EnRevision, E::ConCorrecciones, "Falta firma").empty());
    EXPECT_FALSE(validarCambioEstado(E::Completado, E::EnRevision, "").empty());
    EXPECT_FALSE(validarCambioEstado(E::EnRevision, E::Pendiente, "").empty());
    EXPECT_FALSE(validarCambioEstado(E::EnRevision, E::Entregado, "").empty());
    EXPECT_FALSE(validarCambioEstado(E::ConCorrecciones, E::Completado, "").empty());
}

TEST(Validacion, Alumno) {
    sr::Alumno a{"21580123", "Ana", "Ingeniería Industrial", "", ""};
    EXPECT_TRUE(validarAlumno(a).empty());
    a.matricula = "123";
    EXPECT_FALSE(validarAlumno(a).empty());
    a.matricula = "C21580123";
    a.correo = "mal";
    EXPECT_FALSE(validarAlumno(a).empty());
}
