#include "pantallas/fechas/PantallaFechas.h"

#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

#include "nucleo/Estilo.h"
#include "widgets/Formulario.h"
#include "widgets/Widgets.h"

PantallaFechas::PantallaFechas(Contexto* ctx, QWidget* padre)
    : PantallaCatalogo(ctx, "Fechas", "El calendario del periodo: cuándo vence cada entrega y cuándo cierra cada evaluación.", padre) {
    agregarPildoras({{"Próximas", "prox"}, {"Todo el periodo", "todas"}});
    filtroVisible(false);
    if (ctx_->puede(sr::Accion::EditarFechasYEtapas)) {
        auto* b = ui::boton("Agregar fecha", "prim");
        connect(b, &QPushButton::clicked, this, [this] {
            sr::FechaActividad f;
            f.periodo = ctx_->periodoStd();
            f.tipo = "Entrega";
            editar(f, true);
        });
        ponerAccion(b);
    }
}

void PantallaFechas::llenar() {
    auto r = ctx_->backend->residencias->fechas(ctx_->sesion, 0, ctx_->periodoStd());
    if (!r.ok) {
        vacio("No se pudieron cargar las fechas", conv::q(r.mensaje));
        return;
    }
    auto fs = r.valor;
    std::sort(fs.begin(), fs.end(), [](auto& a, auto& b) { return a.fecha < b.fecha; });
    const bool soloProx = valorPildora() == "prox";
    int mes = -1, n = 0;
    for (const auto& f : fs) {
        const QDate d = conv::fecha(f.fecha);
        const qint64 faltan = ctx_->hoy.daysTo(d);
        if (soloProx && faltan < 0) continue;
        if (d.month() != mes) {
            mes = d.month();
            auto* t = ui::etiqueta(conv::mesesLargos()[mes - 1] + " " + QString::number(d.year()), "tituloMes");
            lista()->addWidget(t);
        }
        ++n;
        auto* dia = ui::etiqueta(QString::number(d.day()) + "\n" + conv::mesesCortos()[d.month() - 1].toUpper(),
                                 faltan >= 0 && faltan <= 7 ? "diaGrandePronto" : "diaGrande");
        dia->setFixedSize(58, 56);
        dia->setAlignment(Qt::AlignCenter);
        QList<QWidget*> acc;
        if (ctx_->puede(sr::Accion::EditarFechasYEtapas)) {
            auto* b = ui::boton("Editar", "sec");
            const sr::FechaActividad copia = f;
            connect(b, &QPushButton::clicked, this, [this, copia] { editar(copia, false); });
            acc << b;
        }
        const QString cuando = faltan == 0  ? QStringLiteral("Hoy")
                               : faltan > 0 ? "En " + conv::plural(int(faltan), "día", "días")
                                            : "Hace " + conv::plural(int(-faltan), "día", "días");
        lista()->addWidget(fila(dia, conv::q(f.descripcion), cuando, {{"Tipo", conv::q(f.tipo)}}, acc,
                                new ui::EtiquetaEstado(faltan < 0 ? "Pasó" : faltan <= 7 ? "Esta semana" : "Próxima",
                                                       faltan < 0 ? "pend" : faltan <= 7 ? "rev" : "ok")));
    }
    ponerConteo(conv::plural(n, "fecha", "fechas") + " · " + conv::periodoBonito(ctx_->periodo));
    if (n == 0) vacio("No hay fechas próximas", "Cambia a “Todo el periodo” para ver las que ya pasaron.");
}

void PantallaFechas::editar(const sr::FechaActividad& f, bool nuevo) {
    QList<std::pair<QString, QString>> formatos{{"Ninguno", "0"}};
    if (auto t = ctx_->backend->documentos->tipos(ctx_->sesion); t.ok)
        for (const auto& x : t.valor) formatos.append({conv::q(x.clave) + " · " + conv::q(x.nombre), QString::number(x.id)});
    QList<Campo> campos = {
        {"descripcion", "Qué pasa ese día", Campo::Tipo::Texto, conv::q(f.descripcion), true, "Ej.: Entrega del reporte final (F24)"},
        {"fecha", "Fecha", Campo::Tipo::Fecha, conv::q(f.fecha), true},
        {"tipo", "Tipo", Campo::Tipo::Opciones, conv::q(f.tipo), true, {},
         {{"Entrega", "Entrega"}, {"Evaluación", "Evaluación"}, {"Actividad", "Actividad"}}},
        {"formato", "Es la fecha límite de", Campo::Tipo::Opciones, QString::number(f.tipoDocumentoId), false, {}, formatos},
        {"evaluacion", "Es el cierre de", Campo::Tipo::Opciones, QString::number(f.numeroEvaluacion), false, {},
         {{"Ninguna evaluación", "0"}, {"1ª evaluación", "1"}, {"2ª evaluación", "2"}, {"3ª evaluación", "3"}}},
    };
    Formulario d(nuevo ? "Agregar fecha" : "Editar fecha", conv::periodoBonito(conv::q(f.periodo)), campos,
                 nuevo ? "Agregar" : "Guardar cambios",
                 [this, f](const Formulario::Valores& v) -> QString {
                     sr::FechaActividad x = f;
                     x.descripcion = conv::s(v["descripcion"]);
                     x.fecha = conv::s(v["fecha"]);
                     x.tipo = conv::s(v["tipo"]);
                     x.tipoDocumentoId = v["formato"].toLongLong();
                     x.numeroEvaluacion = v["evaluacion"].toInt();
                     auto r = ctx_->backend->residencias->guardarFecha(ctx_->sesion, x);
                     return r.ok ? QString() : conv::q(r.mensaje);
                 },
                 this);
    if (d.exec() == QDialog::Accepted) {
        emit aviso("Fecha guardada.");
        emit datosCambiaron();
        recargar();
    }
}
