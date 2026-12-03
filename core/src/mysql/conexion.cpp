#include "mysql/conexion.h"

#include <iostream>

namespace sr::mysql {

sql::Connection& Conexion::obtener() {
    if (con_ && !con_->isClosed() && con_->isValid()) return *con_;
    con_.reset();

    sql::ConnectOptionsMap opciones;
    opciones["hostName"] = sql::SQLString(config_.host);
    opciones["port"] = config_.puerto;
    opciones["userName"] = sql::SQLString(config_.usuario);
    opciones["password"] = sql::SQLString(config_.contrasena);
    opciones["schema"] = sql::SQLString(config_.base);
    opciones["OPT_CHARSET_NAME"] = sql::SQLString("utf8mb4");
    opciones["OPT_CONNECT_TIMEOUT"] = 5;

    sql::mysql::MySQL_Driver* driver = sql::mysql::get_mysql_driver_instance();
    con_.reset(driver->connect(opciones));
    std::unique_ptr<sql::Statement> st(con_->createStatement());
    // Fechas y horas en la zona del sistema, y modo estricto para no truncar datos.
    st->execute(
        "SET SESSION sql_mode = 'STRICT_ALL_TABLES,NO_ZERO_DATE,ERROR_FOR_DIVISION_BY_ZERO'");
    return *con_;
}

int64_t Conexion::ultimoId() {
    std::unique_ptr<sql::Statement> st(obtener().createStatement());
    std::unique_ptr<sql::ResultSet> rs(st->executeQuery("SELECT LAST_INSERT_ID()"));
    rs->next();
    return rs->getInt64(1);
}

Result<Vacio> errorDeBase(const sql::SQLException& e) {
    // El detalle técnico va a la consola para quien depure; al usuario, un mensaje claro.
    std::cerr << "[sr::mysql] error " << e.getErrorCode() << " (" << e.getSQLState()
              << "): " << e.what() << '\n';
    switch (e.getErrorCode()) {
        case 1062:  // ER_DUP_ENTRY
            return Result<Vacio>::error(codigo::kDuplicado,
                                        "Ya existe un registro con esos datos.");
        case 1451:  // ER_ROW_IS_REFERENCED_2
            return Result<Vacio>::error(codigo::kDatosInvalidos,
                                        "No se puede cambiar: otros registros dependen de este.");
        case 1452:  // ER_NO_REFERENCED_ROW_2
            return Result<Vacio>::error(codigo::kDatosInvalidos,
                                        "Uno de los datos seleccionados ya no existe.");
        case 3819:  // ER_CHECK_CONSTRAINT_VIOLATED
        case 1406:  // ER_DATA_TOO_LONG
        case 1366:  // ER_TRUNCATED_WRONG_VALUE_FOR_FIELD
            return Result<Vacio>::error(codigo::kDatosInvalidos,
                                        "Algún dato no es válido o es demasiado largo.");
        case 1044:  // ER_DBACCESS_DENIED_ERROR
        case 1045:  // ER_ACCESS_DENIED_ERROR
        case 1049:  // ER_BAD_DB_ERROR
        case 2002:  // CR_CONNECTION_ERROR
        case 2003:  // CR_CONN_HOST_ERROR
        case 2005:  // CR_UNKNOWN_HOST
        case 2006:  // CR_SERVER_GONE_ERROR
        case 2013:  // CR_SERVER_LOST
            return Result<Vacio>::error(
                codigo::kSinConexion,
                "No se pudo conectar con la base de datos. Revisa que MySQL esté encendido "
                "y que config.ini tenga los datos correctos.");
        default:
            return Result<Vacio>::error(codigo::kInterno,
                                        "Ocurrió un error con la base de datos. Intenta de nuevo.");
    }
}

Result<Vacio> errorInterno() {
    return Result<Vacio>::error(codigo::kInterno, "Ocurrió un error inesperado. Intenta de nuevo.");
}

void textoONulo(sql::PreparedStatement& ps, unsigned int indice, const std::string& valor) {
    if (valor.empty()) {
        ps.setNull(indice, sql::DataType::VARCHAR);
    } else {
        ps.setString(indice, valor);
    }
}

void idONulo(sql::PreparedStatement& ps, unsigned int indice, int64_t valor) {
    if (valor == 0) {
        ps.setNull(indice, sql::DataType::BIGINT);
    } else {
        ps.setInt64(indice, valor);
    }
}

std::string texto(sql::ResultSet& rs, const char* columna) {
    if (rs.isNull(columna)) return {};
    return rs.getString(columna).asStdString();
}

int64_t id(sql::ResultSet& rs, const char* columna) {
    if (rs.isNull(columna)) return 0;
    return rs.getInt64(columna);
}

std::string patronLike(const std::string& texto) {
    std::string r = "%";
    for (char c : texto) {
        if (c == '%' || c == '_' || c == '\\') r += '\\';
        r += c;
    }
    r += '%';
    return r;
}

}  // namespace sr::mysql
