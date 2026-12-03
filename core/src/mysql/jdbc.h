// Encabezados de la API clásica (jdbc) de MySQL Connector/C++.
// vcpkg (9.x, Windows) los instala bajo <jdbc/...>; libmysqlcppconn-dev de Linux, en la raíz.
#pragma once

#if __has_include(<jdbc/mysql_driver.h>)
#include <jdbc/cppconn/datatype.h>
#include <jdbc/cppconn/exception.h>
#include <jdbc/cppconn/prepared_statement.h>
#include <jdbc/cppconn/resultset.h>
#include <jdbc/cppconn/statement.h>
#include <jdbc/mysql_connection.h>
#include <jdbc/mysql_driver.h>
#else
#include <cppconn/datatype.h>
#include <cppconn/exception.h>
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include <cppconn/statement.h>
#include <mysql_connection.h>
#include <mysql_driver.h>
#endif
