-- Datos de demostración: los mismos del backend simulado (core/src/mock/datos_mock.cpp), para
-- presentar o tomar capturas con modo=mysql. SOLO PARA DEMOSTRACIÓN: el instalador nunca lo aplica
-- y las pruebas no lo cargan solo (ver tests/test_mysql_demostracion.cpp).
--
-- Requiere las migraciones y las semillas 001 y 900 (admin/admin2026). Se puede volver a correr.
--   mysql -u root -p sistema_residentes -e "source db/demostracion/datos.sql"
--
-- Contraseñas (las del mock): coordinacion/coord2026, lgarza/asesor2026, rsalinas/asesor2026,
-- 21580123/alumno2026; jperez está desactivado. Los documentos no tienen archivo en disco:
-- abrirlos responde que el archivo cambió o no existe, igual que en el mock.
-- Personas y empresas son ficticias.

SET NAMES utf8mb4;

-- Usuarios (PBKDF2-HMAC-SHA256, 600 000 iteraciones).
INSERT INTO usuario (usuario, hash_contrasena, sal, iteraciones, nombre, rol, activo) VALUES
    ('coordinacion', 'b6b94f3c350b24bde38ad645f579e96461f5ae08029cf0a6a96e40ab57105a97',
     'd70ff92769b1419b67efc23685a54711', 600000, 'Mtra. Claudia Ríos Medina', 'coordinacion', 1),
    ('lgarza', '8d4b576c94412c4ab19a8bfba3c6731814b9432149bf8737657d5a8ba71a3003',
     'cb0e33097a318069b5f522df866a2027', 600000, 'Mtra. Laura Garza Treviño', 'asesor_interno', 1),
    ('rsalinas', '0660710ef1d6f4bf0135f0562460d611dfaf05895aa49830b9d12a0cea274d41',
     'c19210f31bd423e344e0239a5e18c0cb', 600000, 'Ing. Roberto Salinas Peña', 'asesor_externo', 1),
    ('21580123', '87c690d0558d7a84b9d986a310a98b6da6af77305664e50baf5ae2b4b24213fc',
     '4d305b5a79742b29571599e9b137abe4', 600000, 'Ana Sofía Hernández López', 'alumno', 1),
    ('jperez', '2bf6bde85526dec651c2b696ceb47147cc5b3f01bbd3973075cdf009b5af6fd3',
     'ce955ac0e25bd6a7a85696ee1eb6eecf', 600000, 'Juan Pérez (baja)', 'coordinacion', 0)
AS nuevo ON DUPLICATE KEY UPDATE nombre = nuevo.nombre;

SET @coordinacion = (SELECT id FROM usuario WHERE usuario = 'coordinacion');
SET @u_lgarza = (SELECT id FROM usuario WHERE usuario = 'lgarza');
SET @u_rsalinas = (SELECT id FROM usuario WHERE usuario = 'rsalinas');

INSERT INTO alumno (matricula, nombre, carrera, correo, telefono) VALUES
    ('21580123', 'Ana Sofía Hernández López', 'Ingeniería en Tecnologías de la Información y Comunicaciones', 'l21580123@reynosa.tecnm.mx', '899 123 4501'),
    ('21580145', 'Luis Ángel Martínez Cruz', 'Ingeniería Industrial', 'l21580145@reynosa.tecnm.mx', '899 123 4502'),
    ('21580167', 'María Fernanda Treviño Garza', 'Ingeniería en Tecnologías de la Información y Comunicaciones', 'l21580167@reynosa.tecnm.mx', NULL),
    ('21580189', 'José Eduardo Ramírez Salazar', 'Ingeniería Industrial', 'l21580189@reynosa.tecnm.mx', '899 123 4504'),
    ('21580201', 'Valeria Muñoz Castillo', 'Ingeniería en Tecnologías de la Información y Comunicaciones', NULL, NULL),
    ('20580334', 'Diego Alejandro Guerra Ibarra', 'Ingeniería Industrial', 'l20580334@reynosa.tecnm.mx', NULL),
    ('21580223', 'Karla Daniela Peña Reyes', 'Ingeniería Industrial', 'l21580223@reynosa.tecnm.mx', NULL),
    ('21580245', 'Óscar Iván Villarreal Ochoa', 'Ingeniería en Tecnologías de la Información y Comunicaciones', 'l21580245@reynosa.tecnm.mx', '899 123 4508')
AS nuevo ON DUPLICATE KEY UPDATE nombre = nuevo.nombre;

UPDATE alumno SET usuario_id = (SELECT id FROM usuario WHERE usuario = '21580123')
WHERE matricula = '21580123';

-- Asesores. Los internos se reconocen por número de empleado; los externos, por nombre.
INSERT INTO asesor (num_empleado, nombre, tipo, departamento, correo, telefono, usuario_id) VALUES
    ('1042', 'Mtra. Laura Garza Treviño', 'interno', 'Sistemas y Computación', 'laura.garza@reynosa.tecnm.mx', '899 921 0001', @u_lgarza),
    ('1187', 'Dr. Jorge Cantú Leal', 'interno', 'Ingeniería Industrial', 'jorge.cantu@reynosa.tecnm.mx', '899 921 0002', NULL)
AS nuevo ON DUPLICATE KEY UPDATE nombre = nuevo.nombre;
INSERT INTO asesor (nombre, tipo, departamento, correo, telefono, usuario_id)
SELECT 'Ing. Roberto Salinas Peña', 'externo', 'Manufacturas del Norte S.A. de C.V.', 'rsalinas@manufacturasnorte.example', NULL, @u_rsalinas
WHERE NOT EXISTS (SELECT 1 FROM asesor WHERE nombre = 'Ing. Roberto Salinas Peña');
INSERT INTO asesor (nombre, tipo, departamento, correo, telefono)
SELECT 'Lic. Patricia Ramos Leal', 'externo', 'Soluciones Digitales del Golfo', 'pramos@solucionesgolfo.example', '899 450 1122'
WHERE NOT EXISTS (SELECT 1 FROM asesor WHERE nombre = 'Lic. Patricia Ramos Leal');

SET @laura = (SELECT id FROM asesor WHERE num_empleado = '1042');
SET @jorge = (SELECT id FROM asesor WHERE num_empleado = '1187');
SET @roberto = (SELECT id FROM asesor WHERE nombre = 'Ing. Roberto Salinas Peña');
SET @patricia = (SELECT id FROM asesor WHERE nombre = 'Lic. Patricia Ramos Leal');

INSERT INTO proyecto (clave, titulo, objetivo, empresa, carrera_requerida, periodo, asesor_id, en_banco) VALUES
    ('TIC-2026-01', 'Sistema de control de inventario con código de barras', 'Reducir las diferencias de inventario del almacén de refacciones.', 'Soluciones Digitales del Golfo', 'Ingeniería en Tecnologías de la Información y Comunicaciones', 'AGO-DIC 2026', @laura, 0),
    ('IND-2026-01', 'Reducción del tiempo de cambio de modelo con SMED', 'Bajar el tiempo de cambio de modelo de la línea 3 en un 30 %.', 'Manufacturas del Norte S.A. de C.V.', 'Ingeniería Industrial', 'AGO-DIC 2026', @jorge, 0),
    ('TIC-2026-02', 'Tablero de indicadores de producción', 'Mostrar en tiempo real la eficiencia de cada línea.', 'Manufacturas del Norte S.A. de C.V.', 'Ingeniería en Tecnologías de la Información y Comunicaciones', 'AGO-DIC 2026', @laura, 0),
    ('BP-2026-07', 'Aplicación móvil para reportes de mantenimiento', 'Registrar fallas de maquinaria desde el piso de producción.', 'Soluciones Digitales del Golfo', 'Ingeniería en Tecnologías de la Información y Comunicaciones', 'AGO-DIC 2026', NULL, 1),
    ('BP-2026-08', 'Balanceo de la línea de ensamble final', 'Equilibrar las cargas de trabajo entre estaciones.', 'Manufacturas del Norte S.A. de C.V.', 'Ingeniería Industrial', 'AGO-DIC 2026', @jorge, 1)
AS nuevo ON DUPLICATE KEY UPDATE titulo = nuevo.titulo;

INSERT INTO residencia (matricula, proyecto_id, asesor_interno_id, asesor_externo_id, periodo, etapa_actual)
SELECT r.matricula, p.id, r.interno, r.externo, 'AGO-DIC 2026', r.etapa
FROM (
    SELECT '21580123' AS matricula, 'TIC-2026-01' AS clave, @laura AS interno, @patricia AS externo, 'Desarrollo' AS etapa
    UNION ALL SELECT '21580145', 'IND-2026-01', @jorge, @roberto, 'Anteproyecto'
    UNION ALL SELECT '21580167', 'TIC-2026-02', @laura, NULL, 'Asignación'
) AS r
JOIN proyecto p ON p.clave = r.clave
WHERE NOT EXISTS (SELECT 1 FROM residencia x WHERE x.matricula = r.matricula AND x.periodo = 'AGO-DIC 2026');

SET @r1 = (SELECT id FROM residencia WHERE matricula = '21580123' AND periodo = 'AGO-DIC 2026');
SET @r2 = (SELECT id FROM residencia WHERE matricula = '21580145' AND periodo = 'AGO-DIC 2026');

-- Calendario del periodo: fechas límite de cada formato y cierres de evaluación (migración 002).
INSERT INTO fecha_actividad (residencia_id, periodo, tipo, fecha, descripcion, tipo_documento_id, numero_evaluacion)
SELECT NULL, 'AGO-DIC 2026', f.tipo, f.fecha, f.descripcion, t.id, f.numero
FROM (
    SELECT 'Entrega' AS tipo, DATE '2026-08-21' AS fecha, 'Entrega de la solicitud (SOL)' AS descripcion, 'SOL' AS clave, NULL AS numero
    UNION ALL SELECT 'Entrega', DATE '2026-08-21', 'Entrega de la carta de presentación (CPR)', 'CPR', NULL
    UNION ALL SELECT 'Entrega', DATE '2026-08-28', 'Entrega de la carta de aceptación (CAC)', 'CAC', NULL
    UNION ALL SELECT 'Entrega', DATE '2026-09-04', 'Entrega del reporte preliminar (F37)', 'F37', NULL
    UNION ALL SELECT 'Evaluación', DATE '2026-10-02', 'Primera evaluación', NULL, 1
    UNION ALL SELECT 'Entrega', DATE '2026-10-30', 'Entrega del formato de seguimiento (EVS)', 'EVS', NULL
    UNION ALL SELECT 'Evaluación', DATE '2026-11-06', 'Segunda evaluación', NULL, 2
    UNION ALL SELECT 'Entrega', DATE '2026-12-04', 'Entrega del reporte final (F24)', 'F24', 3
    UNION ALL SELECT 'Entrega', DATE '2026-12-11', 'Entrega de la carta de terminación (CTE)', 'CTE', NULL
) AS f
LEFT JOIN tipo_documento t ON t.clave = f.clave
WHERE NOT EXISTS (SELECT 1 FROM fecha_actividad x WHERE x.residencia_id IS NULL AND x.periodo = 'AGO-DIC 2026' AND x.descripcion = f.descripcion);
INSERT INTO fecha_actividad (residencia_id, periodo, tipo, fecha, descripcion)
SELECT @r1, 'AGO-DIC 2026', 'Actividad', DATE '2026-10-16', 'Visita del asesor interno a la empresa'
WHERE NOT EXISTS (SELECT 1 FROM fecha_actividad WHERE residencia_id = @r1 AND descripcion = 'Visita del asesor interno a la empresa');

-- Entregas (sin archivo en disco) y su historial de estados.
INSERT INTO entrega_documento (residencia_id, tipo_documento_id, version, nombre_archivo, ruta_archivo, sha256, tamano_bytes, estado, fecha_entrega, subido_por)
SELECT e.residencia, t.id, e.version, e.archivo, CONCAT(e.matricula, '/', e.residencia, '_', e.clave, '_v', e.version, e.ext), SHA2(e.archivo, 256), e.tamano, e.estado, e.fecha, @coordinacion
FROM (
    SELECT @r1 AS residencia, '21580123' AS matricula, 'SOL' AS clave, 1 AS version, 'solicitud_21580123.pdf' AS archivo, '.pdf' AS ext, 217000 AS tamano, 'completado' AS estado, TIMESTAMP '2026-08-12 10:15:00' AS fecha
    UNION ALL SELECT @r1, '21580123', 'CPR', 1, 'presentacion_21580123.pdf', '.pdf', 254000, 'completado', TIMESTAMP '2026-08-12 10:16:00'
    UNION ALL SELECT @r1, '21580123', 'CAC', 1, 'aceptacion_21580123.pdf', '.pdf', 291000, 'completado', TIMESTAMP '2026-08-20 09:00:00'
    UNION ALL SELECT @r1, '21580123', 'F37', 1, 'F37_21580123.docx', '.docx', 328000, 'con_correcciones', TIMESTAMP '2026-09-03 18:40:00'
    UNION ALL SELECT @r1, '21580123', 'F37', 2, 'F37_21580123_v2.docx', '.docx', 365000, 'en_revision', TIMESTAMP '2026-09-10 12:05:00'
    UNION ALL SELECT @r2, '21580145', 'SOL', 1, 'solicitud_21580145.pdf', '.pdf', 402000, 'entregado', TIMESTAMP '2026-08-14 11:30:00'
) AS e
JOIN tipo_documento t ON t.clave = e.clave
WHERE NOT EXISTS (SELECT 1 FROM entrega_documento x WHERE x.residencia_id = e.residencia AND x.tipo_documento_id = t.id AND x.version = e.version);

INSERT INTO entrega_historial (entrega_id, estado_anterior, estado_nuevo, observaciones, usuario_id, fecha)
SELECT d.id, h.anterior, h.nuevo, h.obs, @coordinacion, h.fecha
FROM (
    SELECT @r1 AS residencia, 'SOL' AS clave, 1 AS version, 'pendiente' AS anterior, 'entregado' AS nuevo, 'Carga de la versión 1' AS obs, TIMESTAMP '2026-08-12 10:15:00' AS fecha
    UNION ALL SELECT @r1, 'SOL', 1, 'entregado', 'completado', NULL, TIMESTAMP '2026-08-13 09:00:00'
    UNION ALL SELECT @r1, 'CPR', 1, 'pendiente', 'entregado', 'Carga de la versión 1', TIMESTAMP '2026-08-12 10:16:00'
    UNION ALL SELECT @r1, 'CPR', 1, 'entregado', 'completado', NULL, TIMESTAMP '2026-08-13 09:01:00'
    UNION ALL SELECT @r1, 'CAC', 1, 'pendiente', 'entregado', 'Carga de la versión 1', TIMESTAMP '2026-08-20 09:00:00'
    UNION ALL SELECT @r1, 'CAC', 1, 'entregado', 'completado', NULL, TIMESTAMP '2026-08-21 08:30:00'
    UNION ALL SELECT @r1, 'F37', 1, 'pendiente', 'entregado', 'Carga de la versión 1', TIMESTAMP '2026-09-03 18:40:00'
    UNION ALL SELECT @r1, 'F37', 1, 'entregado', 'en_revision', NULL, TIMESTAMP '2026-09-04 10:00:00'
    UNION ALL SELECT @r1, 'F37', 1, 'en_revision', 'con_correcciones', 'Falta el cronograma de actividades y la justificación.', TIMESTAMP '2026-09-05 13:20:00'
    UNION ALL SELECT @r1, 'F37', 2, 'pendiente', 'entregado', 'Carga de la versión 2', TIMESTAMP '2026-09-10 12:05:00'
    UNION ALL SELECT @r1, 'F37', 2, 'entregado', 'en_revision', NULL, TIMESTAMP '2026-09-11 09:10:00'
    UNION ALL SELECT @r2, 'SOL', 1, 'pendiente', 'entregado', 'Carga de la versión 1', TIMESTAMP '2026-08-14 11:30:00'
) AS h
JOIN tipo_documento t ON t.clave = h.clave
JOIN entrega_documento d ON d.residencia_id = h.residencia AND d.tipo_documento_id = t.id AND d.version = h.version
WHERE NOT EXISTS (SELECT 1 FROM entrega_historial x WHERE x.entrega_id = d.id AND x.fecha = h.fecha);

INSERT INTO evaluacion (residencia_id, numero, asesor_id, calificacion, observaciones, fecha) VALUES
    (@r1, 1, @laura, 92.00, 'Buen avance en el análisis de requerimientos.', '2026-10-02'),
    (@r1, 1, @patricia, 88.00, 'Cumple con el plan de trabajo.', '2026-10-02')
AS nuevo ON DUPLICATE KEY UPDATE calificacion = nuevo.calificacion;
