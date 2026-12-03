#include "pantallas/catalogos/PantallaUsuarios.h"

#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "nucleo/Estilo.h"
#include "widgets/Formulario.h"
#include "widgets/Widgets.h"

namespace {
const QList<std::pair<QString, QString>> kRoles = {
    {"Coordinación de residencias", "1"}, {"Asesor interno", "2"}, {"Asesor externo", "3"},
    {"Alumno", "4"}, {"Administrador", "0"}};
}

PantallaUsuarios::PantallaUsuarios(Contexto* ctx, QWidget* padre)
    : PantallaCatalogo(ctx, "Usuarios", "Quién puede entrar al sistema y con qué permisos.", padre) {
    agregarPildoras({{"Activos", "a"}, {"Desactivados", "d"}});
    auto* b = ui::boton("Crear usuario", "prim");
    connect(b, &QPushButton::clicked, this, [this] { editar({}, true); });
    ponerAccion(b);
}

void PantallaUsuarios::llenar() {
    sr::Filtro f;
    f.texto = conv::s(texto());
    f.porPagina = 500;
    auto r = ctx_->backend->usuarios->buscar(ctx_->sesion, f);
    if (!r.ok) {
        vacio("No se pudo cargar la lista", conv::q(r.mensaje));
        return;
    }
    int n = 0;
    for (const auto& u : r.valor.elementos) {
        if ((valorPildora() == "a") != u.activo) continue;
        ++n;
        const QString nombre = conv::q(u.nombre);
        QList<QWidget*> acc;
        auto* e = ui::boton("Editar", "sec");
        const sr::Usuario copia = u;
        connect(e, &QPushButton::clicked, this, [this, copia] { editar(copia, false); });
        auto* rc = ui::boton("Restablecer contraseña", "sec");
        connect(rc, &QPushButton::clicked, this, [this, copia] { restablecer(copia); });
        acc << e << rc;
        if (u.activo && u.id != ctx_->sesion.usuarioId) {
            auto* d = ui::boton("Desactivar", "sec");
            connect(d, &QPushButton::clicked, this, [this, copia] {
                if (QMessageBox::question(this, "Desactivar usuario",
                                          "¿Desactivar a " + conv::q(copia.nombre) + "? Ya no podrá entrar al sistema.") !=
                    QMessageBox::Yes)
                    return;
                auto r = ctx_->backend->usuarios->desactivar(ctx_->sesion, copia.id);
                if (!r.ok) QMessageBox::warning(this, "Usuarios", conv::q(r.mensaje));
                else emit aviso("Usuario desactivado.");
                recargar();
            });
            acc << d;
        }
        lista()->addWidget(fila(new ui::Iniciales(conv::iniciales(nombre), 42, estilo::kSup2, estilo::kMarino, nullptr, estilo::kBorde),
                                nombre, conv::q(u.usuario), {{"Rol", conv::textoRol(u.rol)}}, acc,
                                new ui::EtiquetaEstado(u.activo ? "Activo" : "Desactivado", u.activo ? "ok" : "pend")));
    }
    ponerConteo(conv::plural(n, "usuario", "usuarios"));
    if (n == 0) vacio("No hay usuarios en esta lista", "");
}

void PantallaUsuarios::editar(const sr::Usuario& u, bool nuevo) {
    QList<Campo> campos = {
        {"usuario", "Nombre de usuario", Campo::Tipo::Texto, conv::q(u.usuario), true, "Con el que inicia sesión", {}, !nuevo},
        {"nombre", "Nombre completo", Campo::Tipo::Texto, conv::q(u.nombre), true},
        {"rol", "Rol", Campo::Tipo::Opciones, QString::number(static_cast<int>(u.rol)), true, {}, kRoles},
    };
    if (nuevo)
        campos.append({"contrasena", "Contraseña inicial", Campo::Tipo::Contrasena, {}, true,
                       "Pídele que la cambie al entrar"});
    Formulario f(nuevo ? "Crear usuario" : "Editar usuario", {}, campos, nuevo ? "Crear" : "Guardar cambios",
                 [this, u](const Formulario::Valores& v) -> QString {
                     sr::Usuario x = u;
                     x.usuario = conv::s(v["usuario"]);
                     x.nombre = conv::s(v["nombre"]);
                     x.rol = static_cast<sr::Rol>(v["rol"].toInt());
                     auto r = ctx_->backend->usuarios->guardar(ctx_->sesion, x, conv::s(v.value("contrasena")));
                     return r.ok ? QString() : conv::q(r.mensaje);
                 },
                 this);
    if (f.exec() == QDialog::Accepted) {
        emit aviso(nuevo ? "Usuario creado." : "Cambios guardados.");
        recargar();
    }
}

void PantallaUsuarios::restablecer(const sr::Usuario& u) {
    Formulario f("Restablecer contraseña", "Para " + conv::q(u.nombre) + ". También desbloquea la cuenta.",
                 {{"nueva", "Contraseña nueva", Campo::Tipo::Contrasena, {}, true}}, "Restablecer",
                 [this, u](const Formulario::Valores& v) -> QString {
                     auto r = ctx_->backend->usuarios->restablecerContrasena(ctx_->sesion, u.id, conv::s(v["nueva"]));
                     return r.ok ? QString() : conv::q(r.mensaje);
                 },
                 this);
    if (f.exec() == QDialog::Accepted) emit aviso("Contraseña restablecida.");
}
