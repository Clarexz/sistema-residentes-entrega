-- Migración 001: esquema inicial del Sistema Residentes (10 tablas del plan de trabajo).
--
-- Se aplica sobre una base ya creada y seleccionada, por ejemplo:
--   mysql -u root -p sistema_residentes < db/migraciones/001_esquema.sql
-- No crea la base para poder aplicarse igual a `sistema_residentes` y a `sr_test`.
--
-- Una vez en main, este archivo no se edita: cualquier cambio va en 002_..., 003_...
--
-- Convenciones:
--  - InnoDB, utf8mb4 y llaves foráneas explícitas (RNF-04).
--  - Ids BIGINT con signo, para corresponder con int64_t del contrato.
--  - Textos opcionales como NULL (no ''), para que los UNIQUE de columnas opcionales funcionen.
--  - Roles y estados como ENUM en minúsculas; el backend los traduce a los enum de sr/api.h.

SET NAMES utf8mb4;

-- Control de migraciones aplicadas (lo lee el instalador y el asistente de primer arranque).
CREATE TABLE migracion (
    numero      INT          NOT NULL PRIMARY KEY,
    descripcion VARCHAR(200) NOT NULL,
    aplicada_en DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-01, RF-02, RF-18
-- Contraseña: PBKDF2-HMAC-SHA256 sobre el texto UTF-8, sal aleatoria de 16 bytes,
-- `iteraciones` vueltas y 32 bytes de salida. hash y sal se guardan en hexadecimal.
-- Guardar las iteraciones por usuario permite subirlas después sin invalidar cuentas.
CREATE TABLE usuario (
    id                BIGINT       NOT NULL AUTO_INCREMENT PRIMARY KEY,
    usuario           VARCHAR(50)  NOT NULL,
    hash_contrasena   CHAR(64)     NOT NULL,
    sal               CHAR(32)     NOT NULL,
    iteraciones       INT UNSIGNED NOT NULL,
    nombre            VARCHAR(150) NOT NULL,
    rol               ENUM('administrador', 'coordinacion', 'asesor_interno',
                           'asesor_externo', 'alumno') NOT NULL,
    activo            TINYINT(1)   NOT NULL DEFAULT 1,
    intentos_fallidos INT UNSIGNED NOT NULL DEFAULT 0,  -- se bloquea al llegar a 5
    creado_en         DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    actualizado_en    DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    UNIQUE KEY uq_usuario_usuario (usuario)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-03. La matrícula es el número de control del TecNM.
CREATE TABLE alumno (
    matricula  VARCHAR(10)  NOT NULL PRIMARY KEY,
    nombre     VARCHAR(150) NOT NULL,
    carrera    VARCHAR(120) NOT NULL,
    correo     VARCHAR(120) NULL,
    telefono   VARCHAR(30)  NULL,
    usuario_id BIGINT       NULL,  -- cuenta del alumno, si tiene
    UNIQUE KEY uq_alumno_usuario (usuario_id),
    KEY ix_alumno_nombre (nombre),
    CONSTRAINT fk_alumno_usuario FOREIGN KEY (usuario_id) REFERENCES usuario (id)
        ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-05. En asesores externos, `departamento` guarda la empresa y no hay número de empleado.
CREATE TABLE asesor (
    id           BIGINT       NOT NULL AUTO_INCREMENT PRIMARY KEY,
    num_empleado VARCHAR(20)  NULL,
    nombre       VARCHAR(150) NOT NULL,
    tipo         ENUM('interno', 'externo') NOT NULL,
    departamento VARCHAR(150) NOT NULL,
    correo       VARCHAR(120) NULL,
    telefono     VARCHAR(30)  NULL,
    usuario_id   BIGINT       NULL,  -- cuenta con la que el asesor califica (RF-16)
    UNIQUE KEY uq_asesor_num_empleado (num_empleado),
    UNIQUE KEY uq_asesor_usuario (usuario_id),
    KEY ix_asesor_nombre (nombre),
    CONSTRAINT fk_asesor_usuario FOREIGN KEY (usuario_id) REFERENCES usuario (id)
        ON DELETE SET NULL,
    CONSTRAINT ck_asesor_interno_con_empleado
        CHECK (tipo = 'externo' OR num_empleado IS NOT NULL)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-04, RF-15. en_banco = 1: propuesta del Banco de Proyectos (F31).
CREATE TABLE proyecto (
    id                BIGINT       NOT NULL AUTO_INCREMENT PRIMARY KEY,
    clave             VARCHAR(30)  NOT NULL,
    titulo            VARCHAR(250) NOT NULL,
    objetivo          TEXT         NULL,
    empresa           VARCHAR(150) NULL,
    carrera_requerida VARCHAR(120) NULL,
    periodo           VARCHAR(20)  NOT NULL,  -- p. ej. 'AGO-DIC 2026'
    asesor_id         BIGINT       NULL,
    en_banco          TINYINT(1)   NOT NULL DEFAULT 0,
    UNIQUE KEY uq_proyecto_clave (clave),
    KEY ix_proyecto_periodo (periodo),
    KEY ix_proyecto_banco (en_banco, periodo),
    CONSTRAINT fk_proyecto_asesor FOREIGN KEY (asesor_id) REFERENCES asesor (id)
        ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-05, RF-07. Un alumno tiene a lo más una residencia por periodo.
-- Que el asesor interno sea de tipo 'interno' (y el externo 'externo') lo valida el backend.
CREATE TABLE residencia (
    id                BIGINT      NOT NULL AUTO_INCREMENT PRIMARY KEY,
    matricula         VARCHAR(10) NOT NULL,
    proyecto_id       BIGINT      NOT NULL,
    asesor_interno_id BIGINT      NULL,
    asesor_externo_id BIGINT      NULL,
    periodo           VARCHAR(20) NOT NULL,
    etapa_actual      VARCHAR(60) NOT NULL DEFAULT 'Asignación',  -- texto libre (RF-07)
    UNIQUE KEY uq_residencia_alumno_periodo (matricula, periodo),
    KEY ix_residencia_periodo (periodo),
    CONSTRAINT fk_residencia_alumno FOREIGN KEY (matricula) REFERENCES alumno (matricula)
        ON UPDATE CASCADE,
    CONSTRAINT fk_residencia_proyecto FOREIGN KEY (proyecto_id) REFERENCES proyecto (id),
    CONSTRAINT fk_residencia_asesor_interno FOREIGN KEY (asesor_interno_id) REFERENCES asesor (id),
    CONSTRAINT fk_residencia_asesor_externo FOREIGN KEY (asesor_externo_id) REFERENCES asesor (id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-06. residencia_id NULL = fecha general del periodo.
CREATE TABLE fecha_actividad (
    id            BIGINT       NOT NULL AUTO_INCREMENT PRIMARY KEY,
    residencia_id BIGINT       NULL,
    periodo       VARCHAR(20)  NOT NULL,
    tipo          VARCHAR(40)  NOT NULL,  -- entrega, evaluación, actividad...
    fecha         DATE         NOT NULL,
    descripcion   VARCHAR(250) NOT NULL,
    KEY ix_fecha_periodo (periodo, fecha),
    CONSTRAINT fk_fecha_residencia FOREIGN KEY (residencia_id) REFERENCES residencia (id)
        ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-08, RF-11. Catálogo de formatos oficiales; las filas vienen de db/semillas.
CREATE TABLE tipo_documento (
    id          BIGINT       NOT NULL AUTO_INCREMENT PRIMARY KEY,
    clave       VARCHAR(10)  NOT NULL,
    nombre      VARCHAR(150) NOT NULL,
    etapa       VARCHAR(60)  NOT NULL,
    url_openkm  VARCHAR(500) NULL,
    obligatorio TINYINT(1)   NOT NULL DEFAULT 1,
    orden       INT          NOT NULL DEFAULT 0,  -- orden en pantallas y reportes
    UNIQUE KEY uq_tipo_documento_clave (clave)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-09, RF-10, RF-13. Cada carga del mismo formato es una fila nueva con version + 1.
-- El archivo vive en la carpeta de documentos; ruta_archivo es relativa a esa carpeta y
-- sha256 permite comprobar que nunca cambió (RNF-11). Las entregas no se borran.
CREATE TABLE entrega_documento (
    id                BIGINT       NOT NULL AUTO_INCREMENT PRIMARY KEY,
    residencia_id     BIGINT       NOT NULL,
    tipo_documento_id BIGINT       NOT NULL,
    version           INT UNSIGNED NOT NULL,
    nombre_archivo    VARCHAR(255) NOT NULL,  -- nombre original
    ruta_archivo      VARCHAR(500) NOT NULL,
    sha256            CHAR(64)     NOT NULL,
    tamano_bytes      BIGINT       NOT NULL,
    estado            ENUM('pendiente', 'entregado', 'en_revision', 'con_correcciones',
                           'completado') NOT NULL DEFAULT 'entregado',
    fecha_entrega     DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    subido_por        BIGINT       NOT NULL,
    UNIQUE KEY uq_entrega_version (residencia_id, tipo_documento_id, version),
    KEY ix_entrega_estado (estado),
    CONSTRAINT fk_entrega_residencia FOREIGN KEY (residencia_id) REFERENCES residencia (id),
    CONSTRAINT fk_entrega_tipo FOREIGN KEY (tipo_documento_id) REFERENCES tipo_documento (id),
    CONSTRAINT fk_entrega_usuario FOREIGN KEY (subido_por) REFERENCES usuario (id),
    CONSTRAINT ck_entrega_version CHECK (version >= 1)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-13, RF-19. Una fila por cada cambio de estado, incluida la carga inicial.
CREATE TABLE entrega_historial (
    id              BIGINT   NOT NULL AUTO_INCREMENT PRIMARY KEY,
    entrega_id      BIGINT   NOT NULL,
    estado_anterior ENUM('pendiente', 'entregado', 'en_revision', 'con_correcciones',
                         'completado') NOT NULL,
    estado_nuevo    ENUM('pendiente', 'entregado', 'en_revision', 'con_correcciones',
                         'completado') NOT NULL,
    observaciones   TEXT     NULL,
    usuario_id      BIGINT   NOT NULL,
    fecha           DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    KEY ix_historial_entrega (entrega_id, fecha),
    CONSTRAINT fk_historial_entrega FOREIGN KEY (entrega_id) REFERENCES entrega_documento (id),
    CONSTRAINT fk_historial_usuario FOREIGN KEY (usuario_id) REFERENCES usuario (id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

-- RF-12, RF-16. Cada asesor asignado registra su calificación de la 1.ª, 2.ª y 3.ª evaluación.
CREATE TABLE evaluacion (
    id            BIGINT       NOT NULL AUTO_INCREMENT PRIMARY KEY,
    residencia_id BIGINT       NOT NULL,
    numero        TINYINT      NOT NULL,
    asesor_id     BIGINT       NOT NULL,
    calificacion  DECIMAL(5,2) NOT NULL,
    observaciones TEXT         NULL,
    fecha         DATE         NOT NULL,
    UNIQUE KEY uq_evaluacion (residencia_id, numero, asesor_id),
    CONSTRAINT fk_evaluacion_residencia FOREIGN KEY (residencia_id) REFERENCES residencia (id),
    CONSTRAINT fk_evaluacion_asesor FOREIGN KEY (asesor_id) REFERENCES asesor (id),
    CONSTRAINT ck_evaluacion_numero CHECK (numero BETWEEN 1 AND 3),
    CONSTRAINT ck_evaluacion_calificacion CHECK (calificacion BETWEEN 0 AND 100)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;

INSERT INTO migracion (numero, descripcion) VALUES (1, 'Esquema inicial');
