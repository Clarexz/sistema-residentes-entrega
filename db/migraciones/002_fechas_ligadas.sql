-- Migración 002 (contrato v2): una fecha puede ser la fecha límite de un formato o el cierre
-- de una evaluación. Con eso el panel sabe quién va atrasado y qué evaluaciones vencen pronto.
--   mysql -u root -p sistema_residentes < db/migraciones/002_fechas_ligadas.sql

ALTER TABLE fecha_actividad
    ADD COLUMN tipo_documento_id BIGINT NULL AFTER descripcion,
    ADD COLUMN numero_evaluacion TINYINT NULL AFTER tipo_documento_id,
    ADD CONSTRAINT fk_fecha_tipo_documento FOREIGN KEY (tipo_documento_id)
        REFERENCES tipo_documento (id),
    ADD CONSTRAINT ck_fecha_numero_evaluacion
        CHECK (numero_evaluacion IS NULL OR numero_evaluacion BETWEEN 1 AND 3);

INSERT INTO migracion (numero, descripcion) VALUES (2, 'Fechas ligadas a formato o evaluación');
