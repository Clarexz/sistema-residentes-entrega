-- Semilla 001: catálogo de formatos (tipo_documento). Se aplica en desarrollo y en la
-- instalación. Se puede volver a correr: actualiza las filas existentes por su clave.
--
-- PROVISIONAL: solo F24 y F37 son claves oficiales confirmadas (ITR-AC-F24, ITR-AC-F37).
-- Las demás claves, nombres y etapas son tentativas hasta tener la lista oficial de la
-- coordinación. Las URL de OpenKM (RF-08) quedan en NULL hasta conocerlas.

SET NAMES utf8mb4;

INSERT INTO tipo_documento (clave, nombre, etapa, url_openkm, obligatorio, orden) VALUES
    ('SOL', 'Solicitud de residencia profesional',          'Asignación',   NULL, 1, 10),
    ('CPR', 'Carta de presentación',                        'Asignación',   NULL, 1, 20),
    ('CAC', 'Carta de aceptación de la empresa',            'Asignación',   NULL, 1, 30),
    ('F37', 'Reporte preliminar de residencia profesional', 'Anteproyecto', NULL, 1, 40),
    ('EVS', 'Formato de evaluación y seguimiento',          'Desarrollo',   NULL, 1, 50),
    ('F24', 'Reporte de residencia profesional',            'Final',        NULL, 1, 60),
    ('CTE', 'Carta de terminación',                         'Final',        NULL, 1, 70),
    ('ANX', 'Anexos (opcional)',                            'Final',        NULL, 0, 80)
AS nuevo
ON DUPLICATE KEY UPDATE
    nombre = nuevo.nombre,
    etapa = nuevo.etapa,
    obligatorio = nuevo.obligatorio,
    orden = nuevo.orden;
