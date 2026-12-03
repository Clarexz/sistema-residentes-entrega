#include "pantallas/catalogos/PantallaEstudiantes.h"

#include <QPushButton>
#include <QVBoxLayout>

#include "nucleo/Estilo.h"
#include "widgets/Formulario.h"
#include "widgets/Widgets.h"

namespace {
const QList<std::pair<QString, QString>> kCarreras = {
    {"Ingeniería Industrial", "Ingeniería Industrial"},
    {"Ingeniería en TIC", "Ingeniería en Tecnologías de la Información y Comunicaciones"}};
}

PantallaEstudiantes::PantallaEstudiantes(Contexto* ctx, QWidget* padre)
    : PantallaCatalogo(ctx, "Estudiantes", "Los alumnos registrados para hacer su residencia. Pulsa uno para corregir sus datos.", padre) {
    agregarPildoras({{"Todas las carreras", ""}, {"Ing. Industrial", "Industrial"}, {"Ing. en TIC", "Tecnolog"}});
    if (ctx_->puede(sr::Accion::EditarAlumnos)) {
        auto* b = ui::boton("Registrar estudiante", "prim");
        connect(b, &QPushButton::clicked, this, [this] { editar({}, true); });
        ponerAccion(b);
    }
}

void PantallaEstudiantes::llenar() {
    sr::Filtro f;
    f.texto = conv::s(texto());
    f.porPagina = 500;
    auto r = ctx_->backend->alumnos->buscar(ctx_->sesion, f);
    if (!r.ok) {
        vacio("No se pudo cargar la lista", conv::q(r.mensaje));
        return;
    }
    int n = 0;
    for (const auto& a : r.valor.elementos) {
        if (!valorPildora().isEmpty() && !conv::q(a.carrera).contains(valorPildora())) continue;
        ++n;
        const QString nombre = conv::q(a.nombre);
        QList<QWidget*> acc;
        if (ctx_->puede(sr::Accion::EditarAlumnos)) {
            auto* b = ui::boton("Editar", "sec");
            const sr::Alumno copia = a;
            connect(b, &QPushButton::clicked, this, [this, copia] { editar(copia, false); });
            acc << b;
        }
        auto res = ctx_->backend->residencias->porAlumno(ctx_->sesion, a.matricula);
        if (res.ok && !res.valor.empty()) {
            auto* b = ui::boton("Ver expediente", "osc");
            const int64_t id = res.valor.back().id;
            connect(b, &QPushButton::clicked, this, [this, id] { emit abrirSeguimiento({sr::EstadoSeguimiento::Todos, id, false}); });
            acc << b;
        }
        lista()->addWidget(fila(new ui::Iniciales(conv::iniciales(nombre), 42, estilo::kSup2, estilo::kMarino, nullptr, estilo::kBorde),
                                nombre, conv::q(a.matricula) + " · " + conv::carreraCorta(a.carrera),
                                {{"Correo", conv::q(a.correo)}, {"Teléfono", conv::q(a.telefono)}}, acc,
                                new ui::EtiquetaEstado(res.ok && !res.valor.empty() ? "Con residencia" : "Sin residencia",
                                                       res.ok && !res.valor.empty() ? "ok" : "pend")));
    }
    ponerConteo(conv::plural(n, "estudiante", "estudiantes"));
    if (n == 0) vacio("No hay estudiantes con ese filtro", "Prueba con otro nombre o número de control, o registra uno nuevo.");
}

void PantallaEstudiantes::editar(const sr::Alumno& a, bool nuevo) {
    QList<Campo> campos = {
        {"matricula", "Número de control", Campo::Tipo::Texto, conv::q(a.matricula), true, "Ej.: 21580123", {}, !nuevo},
        {"nombre", "Nombre completo", Campo::Tipo::Texto, conv::q(a.nombre), true, "Nombre y apellidos"},
        {"carrera", "Carrera", Campo::Tipo::Opciones, conv::q(a.carrera), true, {}, kCarreras},
        {"correo", "Correo institucional", Campo::Tipo::Texto, conv::q(a.correo), false, "l21580123@reynosa.tecnm.mx"},
        {"telefono", "Teléfono", Campo::Tipo::Texto, conv::q(a.telefono), false, "10 dígitos"},
    };
    Formulario f(nuevo ? "Registrar estudiante" : "Editar estudiante",
                 nuevo ? "Después podrás asignarle un proyecto desde el Banco de proyectos." : QString(), campos,
                 nuevo ? "Registrar" : "Guardar cambios",
                 [this](const Formulario::Valores& v) -> QString {
                     sr::Alumno x;
                     x.matricula = conv::s(v["matricula"]);
                     x.nombre = conv::s(v["nombre"]);
                     x.carrera = conv::s(v["carrera"]);
                     x.correo = conv::s(v["correo"]);
                     x.telefono = conv::s(v["telefono"]);
                     auto r = ctx_->backend->alumnos->guardar(ctx_->sesion, x);
                     return r.ok ? QString() : conv::q(r.mensaje);
                 },
                 this);
    if (f.exec() == QDialog::Accepted) {
        emit aviso(nuevo ? "Estudiante registrado." : "Cambios guardados.");
        recargar();
    }
}
