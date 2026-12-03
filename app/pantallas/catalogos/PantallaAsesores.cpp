#include "pantallas/catalogos/PantallaAsesores.h"

#include <QPushButton>
#include <QVBoxLayout>
#include <map>

#include "nucleo/Estilo.h"
#include "widgets/Formulario.h"
#include "widgets/Widgets.h"

PantallaAsesores::PantallaAsesores(Contexto* ctx, QWidget* padre)
    : PantallaCatalogo(ctx, "Asesores", "Docentes del Tecnológico y asesores de las empresas, con cuántos residentes llevan.", padre) {
    agregarPildoras({{"Todos", ""}, {"Internos", "i"}, {"Externos", "e"}});
    if (ctx_->puede(sr::Accion::EditarAsesores)) {
        auto* b = ui::boton("Registrar asesor", "prim");
        connect(b, &QPushButton::clicked, this, [this] { editar({}, true); });
        ponerAccion(b);
    }
}

void PantallaAsesores::llenar() {
    auto& be = *ctx_->backend;
    sr::Filtro f;
    f.texto = conv::s(texto());
    f.porPagina = 500;
    auto r = be.asesores->buscar(ctx_->sesion, f);
    if (!r.ok) {
        vacio("No se pudo cargar la lista", conv::q(r.mensaje));
        return;
    }
    // Residentes por asesor en el periodo
    std::map<int64_t, int> carga;
    sr::FiltroSeguimiento fs;
    fs.periodo = ctx_->periodoStd();
    fs.base.porPagina = 500;
    if (auto rs = be.residencias->buscar(ctx_->sesion, fs); rs.ok)
        for (const auto& x : rs.valor.elementos) {
            ++carga[x.asesorInternoId];
            ++carga[x.asesorExternoId];
        }
    int n = 0;
    for (const auto& a : r.valor.elementos) {
        const bool interno = a.tipo == sr::TipoAsesor::Interno;
        if (valorPildora() == "i" && !interno) continue;
        if (valorPildora() == "e" && interno) continue;
        ++n;
        const QString nombre = conv::q(a.nombre);
        QList<QWidget*> acc;
        if (ctx_->puede(sr::Accion::EditarAsesores)) {
            auto* b = ui::boton("Editar", "sec");
            const sr::Asesor copia = a;
            connect(b, &QPushButton::clicked, this, [this, copia] { editar(copia, false); });
            acc << b;
        }
        const int c = carga[a.id];
        lista()->addWidget(fila(new ui::Iniciales(conv::iniciales(nombre), 42, interno ? estilo::kMarino : estilo::kSup2,
                                                  interno ? QColor(Qt::white) : estilo::kMarino, nullptr, estilo::kBorde),
                                nombre, (interno ? "Interno · " : "Externo · ") + conv::q(a.departamento),
                                {{"Residentes este periodo", c ? QString::number(c) : QStringLiteral("Ninguno")},
                                 {"Correo", conv::q(a.correo)},
                                 {"Cuenta para calificar", a.usuarioId ? QStringLiteral("Sí") : QStringLiteral("Sin cuenta")}},
                                acc));
    }
    ponerConteo(conv::plural(n, "asesor", "asesores"));
    if (n == 0) vacio("No hay asesores con ese filtro", "Prueba con otro nombre o registra uno nuevo.");
}

void PantallaAsesores::editar(const sr::Asesor& a, bool nuevo) {
    QList<std::pair<QString, QString>> cuentas{{"Sin cuenta", "0"}};
    if (ctx_->puede(sr::Accion::AdministrarUsuarios)) {
        sr::Filtro f;
        f.porPagina = 500;
        if (auto ru = ctx_->backend->usuarios->buscar(ctx_->sesion, f); ru.ok)
            for (const auto& u : ru.valor.elementos)
                if (u.rol == sr::Rol::AsesorInterno || u.rol == sr::Rol::AsesorExterno)
                    cuentas.append({conv::q(u.nombre) + " (" + conv::q(u.usuario) + ")", QString::number(u.id)});
    }
    QList<Campo> campos = {
        {"nombre", "Nombre completo", Campo::Tipo::Texto, conv::q(a.nombre), true},
        {"tipo", "Tipo", Campo::Tipo::Opciones, a.tipo == sr::TipoAsesor::Externo ? "e" : "i", true, {},
         {{"Interno (docente del ITR)", "i"}, {"Externo (de la empresa)", "e"}}},
        {"departamento", "Departamento o empresa", Campo::Tipo::Texto, conv::q(a.departamento), true},
        {"correo", "Correo", Campo::Tipo::Texto, conv::q(a.correo), false},
        {"telefono", "Teléfono", Campo::Tipo::Texto, conv::q(a.telefono), false},
    };
    if (cuentas.size() > 1)
        campos.append({"usuario", "Cuenta con la que califica", Campo::Tipo::Opciones, QString::number(a.usuarioId), false, {}, cuentas});
    Formulario f(nuevo ? "Registrar asesor" : "Editar asesor", {}, campos, nuevo ? "Registrar" : "Guardar cambios",
                 [this, a, nuevo](const Formulario::Valores& v) -> QString {
                     sr::Asesor x = a;
                     x.nombre = conv::s(v["nombre"]);
                     x.tipo = v["tipo"] == "e" ? sr::TipoAsesor::Externo : sr::TipoAsesor::Interno;
                     x.numEmpleado = nuevo ? std::string() : a.numEmpleado;  // ya no se captura en la interfaz
                     x.departamento = conv::s(v["departamento"]);
                     x.correo = conv::s(v["correo"]);
                     x.telefono = conv::s(v["telefono"]);
                     if (v.contains("usuario")) x.usuarioId = v["usuario"].toLongLong();
                     auto r = ctx_->backend->asesores->guardar(ctx_->sesion, x);
                     return r.ok ? QString() : conv::q(r.mensaje);
                 },
                 this);
    if (f.exec() == QDialog::Accepted) {
        emit aviso("Asesor guardado.");
        recargar();
    }
}
