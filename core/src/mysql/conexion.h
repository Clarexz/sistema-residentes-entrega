// Conexión a MySQL compartida por todos los servicios MySql*.
// La app es de un solo hilo y una sola PC: una conexión basta y se reabre si se cae.
#pragma once

#include <memory>
#include <string>

#include "mysql/jdbc.h"
#include "sr/api.h"

namespace sr::mysql {

class Conexion {
public:
    explicit Conexion(Config config) : config_(std::move(config)) {}

    // Abre la conexión o comprueba que siga viva. Lanza sql::SQLException si no puede.
    sql::Connection& obtener();

    // Sentencia preparada lista para recibir parámetros.
    std::unique_ptr<sql::PreparedStatement> preparar(const std::string& consulta) {
        return std::unique_ptr<sql::PreparedStatement>(obtener().prepareStatement(consulta));
    }

    // Último AUTO_INCREMENT generado en esta conexión.
    int64_t ultimoId();

    const Config& config() const { return config_; }

private:
    Config config_;
    std::unique_ptr<sql::Connection> con_;
};

// Transacción RAII: si no se llama a confirmar(), el destructor deshace los cambios
// (también cuando una excepción sale del bloque).
class Transaccion {
public:
    explicit Transaccion(Conexion& c) : con_(c.obtener()) { con_.setAutoCommit(false); }
    ~Transaccion() {
        try {
            if (!confirmada_) con_.rollback();
            con_.setAutoCommit(true);
        } catch (...) {
            // La conexión pudo haberse caído; la siguiente llamada la reabre.
        }
    }
    void confirmar() {
        con_.commit();
        confirmada_ = true;
    }
    Transaccion(const Transaccion&) = delete;
    Transaccion& operator=(const Transaccion&) = delete;

private:
    sql::Connection& con_;
    bool confirmada_ = false;
};

// Ejecuta `f` y convierte cualquier excepción del conector en un Result con un mensaje
// para el usuario. Así ningún servicio deja escapar excepciones hacia app/.
template <class T, class F>
Result<T> protegido(F&& f);

// Traducción del error de MySQL a código y mensaje del contrato.
Result<Vacio> errorDeBase(const sql::SQLException& e);
Result<Vacio> errorInterno();

template <class T, class F>
Result<T> protegido(F&& f) {
    try {
        return f();
    } catch (const sql::SQLException& e) {
        auto r = errorDeBase(e);
        return Result<T>::error(r.codigo, r.mensaje);
    } catch (const std::exception&) {
        auto r = errorInterno();
        return Result<T>::error(r.codigo, r.mensaje);
    }
}

// Parámetro de texto opcional: vacío se guarda como NULL.
void textoONulo(sql::PreparedStatement& ps, unsigned int indice, const std::string& valor);
void idONulo(sql::PreparedStatement& ps, unsigned int indice, int64_t valor);

// Lectura de columnas que pueden ser NULL.
std::string texto(sql::ResultSet& rs, const char* columna);
int64_t id(sql::ResultSet& rs, const char* columna);

// Patrón para LIKE '%texto%' con %, _ y \ escapados.
std::string patronLike(const std::string& texto);

}  // namespace sr::mysql
