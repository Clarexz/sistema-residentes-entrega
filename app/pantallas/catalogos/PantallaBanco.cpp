#include "pantallas/catalogos/PantallaBanco.h"

#include <QPushButton>
#include <QVBoxLayout>
#include <map>

#include "nucleo/Estilo.h"
#include "widgets/Formulario.h"
#include "widgets/Widgets.h"

PantallaBanco::PantallaBanco(Contexto* ctx, QWidget* padre)
    : PantallaCatalogo(ctx, "Banco de proyectos",
                       "Propuestas de empresas (F31) y proyectos en curso. Asigna un residente a las propuestas libres.", padre) {
    agregarPildoras({{"Propuestas libres", "banco"}, {"Todos los proyectos", "todos"}});
    if (ctx_->puede(sr::Accion::EditarProyectos)) {
        auto* b = ui::boton("Registrar proyecto", "prim");
        connect(b, &QPushButton::clicked, this, [this] {
            sr::Proyecto p;
            p.periodo = ctx_->periodoStd();
            p.enBanco = true;
            editar(p, true);
        });
        ponerAccion(b);
    }
}

void PantallaBanco::llenar() {
    auto& be = *ctx_->backend;
    sr::Filtro f;
    f.texto = conv::s(texto());
    f.porPagina = 500;
    auto r = be.proyectos->buscar(ctx_->sesion, f, valorPildora() == "banco");
    if (!r.ok) {
        vacio("No se pudo cargar el banco", conv::q(r.mensaje));
        return;
    }
    std::map<int64_t, QString> asesores;
    sr::Filtro fa;
    fa.porPagina = 500;
    if (auto ra = be.asesores->buscar(ctx_->sesion, fa); ra.ok)
        for (const auto& a : ra.valor.elementos) asesores[a.id] = conv::nombreCorto(conv::q(a.nombre));

    for (const auto& p : r.valor.elementos) {
        QList<QWidget*> acc;
        if (ctx_->puede(sr::Accion::EditarProyectos)) {
            auto* b = ui::boton("Ver detalle", "sec");
            const sr::Proyecto copia = p;
            connect(b, &QPushButton::clicked, this, [this, copia] { editar(copia, false); });
            acc << b;
        }
        if (p.enBanco && ctx_->puede(sr::Accion::AsignarAsesores)) {
            auto* b = ui::boton("Asignar residente", "prim");
            const sr::Proyecto copia = p;
            connect(b, &QPushButton::clicked, this, [this, copia] { asignar(copia); });
            acc << b;
        }
        auto* clave = ui::etiqueta(conv::q(p.clave), "claveProyecto");
        clave->setFixedWidth(92);
        clave->setAlignment(Qt::AlignCenter);
        lista()->addWidget(fila(clave, conv::q(p.titulo), conv::q(p.empresa),
                                {{"Carrera", conv::carreraCorta(p.carreraRequerida)},
                                 {"Asesor", p.asesorId ? asesores[p.asesorId] : QStringLiteral("Sin asesor")},
                                 {"Periodo", conv::periodoBonito(conv::q(p.periodo))}},
                                acc, new ui::EtiquetaEstado(p.enBanco ? "Libre" : "En curso", p.enBanco ? "ok" : "pend")));
    }
    ponerConteo(conv::plural(int(r.valor.elementos.size()), "proyecto", "proyectos"));
    if (r.valor.elementos.empty())
        vacio(valorPildora() == "banco" ? "No hay propuestas libres" : "No hay proyectos",
              "Registra la propuesta que entregó la empresa en el formato F31.");
}

void PantallaBanco::editar(const sr::Proyecto& p, bool nuevo) {
    QList<std::pair<QString, QString>> asesores{{"Sin asesor", "0"}};
    sr::Filtro fa;
    fa.porPagina = 500;
    if (auto ra = ctx_->backend->asesores->buscar(ctx_->sesion, fa); ra.ok)
        for (const auto& a : ra.valor.elementos)
            if (a.tipo == sr::TipoAsesor::Interno) asesores.append({conv::q(a.nombre), QString::number(a.id)});
    QList<Campo> campos = {
        {"clave", "Clave", Campo::Tipo::Texto, conv::q(p.clave), true, "Ej.: P-2026-031"},
        {"titulo", "Título del proyecto", Campo::Tipo::Texto, conv::q(p.titulo), true},
        {"empresa", "Empresa", Campo::Tipo::Texto, conv::q(p.empresa), true},
        {"objetivo", "Objetivo", Campo::Tipo::TextoLargo, conv::q(p.objetivo), false, "Qué debe lograr el residente"},
        {"carrera", "Carrera requerida", Campo::Tipo::Opciones, conv::q(p.carreraRequerida), true, {},
         {{"Ingeniería Industrial", "Ingeniería Industrial"},
          {"Ingeniería en TIC", "Ingeniería en Tecnologías de la Información y Comunicaciones"}}},
        {"asesor", "Asesor interno sugerido", Campo::Tipo::Opciones, QString::number(p.asesorId), false, {}, asesores},
    };
    Formulario f(nuevo ? "Registrar proyecto" : "Proyecto " + conv::q(p.clave), conv::periodoBonito(conv::q(p.periodo)), campos,
                 nuevo ? "Registrar" : "Guardar cambios",
                 [this, p](const Formulario::Valores& v) -> QString {
                     sr::Proyecto x = p;
                     x.clave = conv::s(v["clave"]);
                     x.titulo = conv::s(v["titulo"]);
                     x.empresa = conv::s(v["empresa"]);
                     x.objetivo = conv::s(v["objetivo"]);
                     x.carreraRequerida = conv::s(v["carrera"]);
                     x.asesorId = v["asesor"].toLongLong();
                     auto r = ctx_->backend->proyectos->guardar(ctx_->sesion, x);
                     return r.ok ? QString() : conv::q(r.mensaje);
                 },
                 this);
    if (f.exec() == QDialog::Accepted) {
        emit aviso("Proyecto guardado.");
        recargar();
    }
}

void PantallaBanco::asignar(const sr::Proyecto& p) {
    auto& be = *ctx_->backend;
    QList<std::pair<QString, QString>> alumnos, internos{{"Sin asignar", "0"}}, externos{{"Sin asignar", "0"}};
    sr::Filtro f;
    f.porPagina = 500;
    if (auto ra = be.alumnos->buscar(ctx_->sesion, f); ra.ok)
        for (const auto& a : ra.valor.elementos) {
            auto res = be.residencias->porAlumno(ctx_->sesion, a.matricula);
            const bool libre = res.ok && std::none_of(res.valor.begin(), res.valor.end(),
                                                      [&](auto& x) { return x.periodo == p.periodo; });
            if (libre && a.carrera == p.carreraRequerida)
                alumnos.append({conv::q(a.nombre) + " · " + conv::q(a.matricula), conv::q(a.matricula)});
        }
    if (auto ra = be.asesores->buscar(ctx_->sesion, f); ra.ok)
        for (const auto& a : ra.valor.elementos)
            (a.tipo == sr::TipoAsesor::Interno ? internos : externos).append({conv::q(a.nombre), QString::number(a.id)});
    if (alumnos.isEmpty()) {
        emit aviso("No hay estudiantes de " + conv::carreraCorta(p.carreraRequerida) + " sin residencia este periodo.");
        return;
    }
    QList<Campo> campos = {
        {"alumno", "Residente", Campo::Tipo::Opciones, {}, true, {}, alumnos},
        {"interno", "Asesor interno", Campo::Tipo::Opciones, QString::number(p.asesorId), false, {}, internos},
        {"externo", "Asesor externo (de la empresa)", Campo::Tipo::Opciones, "0", false, {}, externos},
    };
    Formulario d("Asignar residente", conv::q(p.clave) + " · " + conv::q(p.titulo), campos, "Asignar",
                 [this, p](const Formulario::Valores& v) -> QString {
                     sr::Residencia r;
                     r.matricula = conv::s(v["alumno"]);
                     r.proyectoId = p.id;
                     r.asesorInternoId = v["interno"].toLongLong();
                     r.asesorExternoId = v["externo"].toLongLong();
                     r.periodo = p.periodo;
                     r.etapaActual = "Asignación";
                     auto res = ctx_->backend->residencias->guardar(ctx_->sesion, r);
                     return res.ok ? QString() : conv::q(res.mensaje);
                 },
                 this);
    if (d.exec() == QDialog::Accepted) {
        emit aviso("Residente asignado.");
        emit datosCambiaron();
        recargar();
    }
}
