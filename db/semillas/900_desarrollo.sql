-- Semilla 900: SOLO PARA DESARROLLO Y PRUEBAS. El instalador nunca aplica las semillas 9xx:
-- en la PC de la universidad el administrador lo crea el asistente de primer arranque.
--
-- Crea el usuario `admin` con la contraseña `admin2026` (la misma del backend simulado).
-- Hash: PBKDF2-HMAC-SHA256, 600 000 iteraciones, 32 bytes, sal en hexadecimal.

SET NAMES utf8mb4;

INSERT INTO usuario (usuario, hash_contrasena, sal, iteraciones, nombre, rol)
VALUES ('admin',
        'd28657cd1fdd98f78dd64a6b582970c04c9c636e74999cd5be03904a10dcfac4',
        '41b2a041d31ff370e9b32265aeef4073',
        600000,
        'Administrador del sistema',
        'administrador')
-- Si ya existe, no cambia nada.
AS nuevo
ON DUPLICATE KEY UPDATE usuario.usuario = nuevo.usuario;
