#include "pantallas/inicio/PantallaInicio.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QTime>
#include <QVBoxLayout>
#include <map>

#include "nucleo/Estilo.h"
#include "widgets/Buscador.h"
#include "widgets/Widgets.h"

using namespace estilo;
using sr::EstadoSeguimiento;

PantallaInicio::PantallaInicio(Contexto* ctx, QWidget* padre) : PantallaBase(ctx, padre) {
    auto* raiz = new QVBoxLayout(this);
    raiz->setContentsMargins(0, 0, 0, 0);
    raiz->setSpacing(22);

    // Encabezado fijo: saludo + resumen + buscador
    auto* cab = new QHBoxLayout;
    cab->setSpacing(16);
    auto* t = new QVBoxLayout;
    t->setSpacing(4);
    saludo_ = ui::etiqueta("", "tituloPantalla", this);
    resumen_ = ui::etiqueta("", "subPantalla", this);
    resumen_->setTextFormat(Qt::RichText);
    t->addWidget(saludo_);
    t->addWidget(resumen_);
    cab->addLayout(t, 1);
    cab->addWidget(crearBuscador("Buscar alumno, proyecto o documento"), 0, Qt::AlignBottom);
    raiz->addLayout(cab);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setProperty("rol", "scroll");
    auto* cont = new QWidget;
    cont->setProperty("rol", "fondo");
    contenido_ = new QVBoxLayout(cont);
    contenido_->setContentsMargins(0, 4, 10, 10);
    contenido_->setSpacing(22);
    scroll->setWidget(cont);
    raiz->addWidget(scroll, 1);
}

void PantallaInicio::recargar() {
    ui::limpiar(contenido_);
    const auto& s = ctx_->sesion;
    auto& be = *ctx_->backend;
    const std::string periodo = ctx_->periodoStd();

    const int hora = QTime::currentTime().hour();
    const QString saludo = hora < 12 ? "Buenos días" : hora < 19 ? "Buenas tardes" : "Buenas noches";
    saludo_->setText(saludo + ", " + conv::primerNombre(conv::q(s.nombre)));

    auto rp = be.panel->resumen(s, periodo);
    if (!rp.ok) {
        resumen_->setText(conv::q(rp.mensaje));
        return;
    }
    const sr::ResumenPanel& p = rp.valor;

    // Próxima evaluación y fechas que vienen
    std::vector<sr::FechaActividad> proximas;
    QString cierreEval;
    if (auto rf = be.residencias->fechas(s, 0, periodo); rf.ok) {
        auto fs = rf.valor;
        std::sort(fs.begin(), fs.end(), [](auto& a, auto& b) { return a.fecha < b.fecha; });
        for (const auto& f : fs) {
            if (conv::fecha(f.fecha) < ctx_->hoy) continue;
            if (proximas.size() < 3) proximas.push_back(f);
            if (f.numeroEvaluacion > 0 && cierreEval.isEmpty()) {
                const QDate d = conv::fecha(f.fecha);
                cierreEval = QStringLiteral("%1 de %2").arg(d.day()).arg(conv::mesesLargos()[d.month() - 1].toLower());
            }
        }
    }

    QStringList partes;
    if (p.documentosPorRevisar > 0)
        partes << "<b>" + conv::plural(p.documentosPorRevisar, "documento", "documentos") + "</b> esperando tu revisión";
    if (p.evaluacionesProximas > 0)
        partes << "<b>" + conv::plural(p.evaluacionesProximas, "evaluación", "evaluaciones") + "</b> por cerrar esta semana";
    resumen_->setText(partes.isEmpty() ? QStringLiteral("No tienes pendientes urgentes. Todo va al día.")
                                       : "Tienes " + partes.join(" y ") + ".");

    int masDe5 = 0;
    sr::FiltroSeguimiento fr;
    fr.periodo = periodo;
    fr.base.porPagina = 500;
    fr.estado = EstadoSeguimiento::PorRevisar;
    auto rc = be.residencias->buscar(s, fr);
    if (rc.ok)
        for (const auto& r : rc.valor.elementos) masDe5 += r.diasEsperando > 5 ? 1 : 0;

    // 1. Tarjetas de tarea
    auto* tareas = new QGridLayout;
    tareas->setSpacing(16);
    auto ir = [this](EstadoSeguimiento e, bool atrasados = false) {
        return [this, e, atrasados] { emit abrirSeguimiento({e, 0, atrasados}); };
    };
    tareas->addWidget(tarjetaTarea("file-text", p.documentosPorRevisar ? "aviso" : "", p.documentosPorRevisar,
                                   p.documentosPorRevisar == 1 ? "documento" : "documentos",
                                   "Esperan que los revises y apruebes",
                                   masDe5 ? conv::plural(masDe5, "residente espera", "residentes esperan") + " más de 5 días"
                                          : "Nadie espera más de 5 días",
                                   "Revisar", ir(EstadoSeguimiento::PorRevisar)),
                      0, 0);
    tareas->addWidget(tarjetaTarea("triangle-alert", p.atrasados ? "error" : "", p.atrasados,
                                   "residentes", "Van atrasados con sus entregas",
                                   p.atrasados ? "Contáctalos esta semana" : "Nadie va atrasado",
                                   "Ver quiénes", ir(EstadoSeguimiento::Todos, true)),
                      0, 1);
    tareas->addWidget(tarjetaTarea("square-check-big", "", p.evaluacionesProximas, "evaluaciones",
                                   cierreEval.isEmpty() ? "Por calificar en los próximos días"
                                                        : "Se califican antes del " + cierreEval,
                                   "Cierran en 7 días o menos", "Ver lista",
                                   ir(EstadoSeguimiento::Todos)),
                      0, 2);
    tareas->addWidget(tarjetaTarea("users", "", p.activos, "residentes",
                                   "Están haciendo su residencia este periodo",
                                   conv::periodoBonito(ctx_->periodo), "Ver todos",
                                   ir(EstadoSeguimiento::Todos)),
                      0, 3);
    for (int c = 0; c < 4; ++c) tareas->setColumnStretch(c, 1);
    contenido_->addLayout(tareas);

    // 2. Avance por mes
    if (auto ra = be.panel->avancePorMes(s, periodo); ra.ok)
        contenido_->addWidget(avance(ra.valor));

    // 3. Cola + fechas
    auto* fila = new QHBoxLayout;
    fila->setSpacing(20);
    if (rc.ok) fila->addWidget(cola(rc.valor.elementos, rc.valor.total), 3);
    fila->addWidget(fechas(proximas), 2);
    contenido_->addLayout(fila);
    contenido_->addStretch(1);
}

QWidget* PantallaInicio::tarjetaTarea(const QString& icono, const QString& variante, int cifra,
                                      const QString& unidad, const QString& frase, const QString& pie,
                                      const QString& accion, std::function<void()> alPulsar) {
    auto* t = new ui::Clicable(std::move(alPulsar));
    t->setProperty("rol", "tarjetaTarea");
    ui::sombra(t);
    auto* v = new QVBoxLayout(t);
    v->setContentsMargins(22, 22, 22, 18);
    v->setSpacing(14);
    v->addWidget(ui::cajaIcono(icono, variante, 42, t));
    auto* c = new QHBoxLayout;
    c->setSpacing(8);
    c->addWidget(ui::etiqueta(QString::number(cifra), "cifra", t), 0, Qt::AlignBaseline);
    c->addWidget(ui::etiqueta(unidad, "unidad", t), 1, Qt::AlignBaseline);
    v->addLayout(c);
    v->addWidget(ui::etiqueta(frase, "fraseTarea", t));
    v->addStretch(1);
    auto* linea = new QFrame(t);
    linea->setProperty("rol", "linea");
    linea->setFixedHeight(1);
    v->addWidget(linea);
    // El texto del pie y el enlace van uno sobre otro: lado a lado, en ventanas angostas el texto se
    // quedaba con una columna de 70 px y se partía en cinco renglones. El pie reserva dos renglones para
    // que las líneas de las cuatro tarjetas queden a la misma altura.
    auto* piePie = ui::etiqueta(pie, "min", t);
    piePie->setMinimumHeight(2 * piePie->fontMetrics().lineSpacing());
    piePie->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    v->addWidget(piePie);
    auto* a = ui::boton(accion, "lnk", {}, t);
    a->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* p = new QHBoxLayout;
    p->addStretch(1);
    p->addWidget(a);
    v->addLayout(p);
    return t;
}

QWidget* PantallaInicio::avance(const std::vector<sr::AvanceMes>& meses) {
    auto* t = new ui::Tarjeta("¿Cómo van las entregas este periodo?",
                              "Cada barra es un mes con fechas de entrega. Pulsa un mes para ver a sus residentes.");
    int ok = 0, rev = 0, atr = 0;
    for (const auto& m : meses) {
        ok += m.alCorriente;
        rev += m.porRevisar;
        atr += m.atrasados;
    }
    // Totales con su color
    auto* tot = new QHBoxLayout;
    tot->setSpacing(28);
    auto total = [&](int n, const QString& txt, const QColor& c) {
        auto* w = new QWidget;
        auto* v = new QVBoxLayout(w);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(0);
        v->addWidget(ui::etiqueta(QString::number(n), "cifraMedia", w));
        auto* h = new QHBoxLayout;
        h->setSpacing(7);
        auto* cuadro = new QFrame(w);
        cuadro->setFixedSize(12, 12);
        cuadro->setStyleSheet(QStringLiteral("background:%1;border-radius:3px;").arg(c.name()));
        h->addWidget(cuadro);
        auto* leyenda = ui::etiqueta(txt, "sub", w);
        leyenda->setWordWrap(false);  // una sola línea: con salto de línea, la leyenda se partía o se cortaba
        h->addWidget(leyenda);
        v->addLayout(h);
        tot->addWidget(w);
    };
    total(ok, "Al corriente", kAcento);
    total(rev, "Esperan tu revisión", kAviso);
    total(atr, "Atrasados", kError);
    tot->addStretch(1);
    t->cuerpo()->addLayout(tot);
    t->cuerpo()->addSpacing(18);

    if (meses.empty()) t->cuerpo()->addWidget(ui::etiqueta("Este periodo todavía no tiene fechas de entrega.", "sub", t));
    for (const auto& m : meses) {
        auto* fila = new ui::Clicable([this] { emit abrirSeguimiento({EstadoSeguimiento::Todos, 0, false}); }, t);
        fila->setProperty("rol", "filaMes");
        fila->setMinimumHeight(44);
        auto* h = new QHBoxLayout(fila);
        h->setContentsMargins(10, 8, 10, 8);
        h->setSpacing(16);
        auto* nom = ui::etiqueta(conv::nombreMes(m.mes), "nombreMes", fila);
        nom->setWordWrap(false);
        nom->setMinimumWidth(110);  // crece si el nombre del mes lo pide, nunca lo corta
        h->addWidget(nom);
        h->addWidget(new ui::BarraSegmentada({{m.alCorriente, kAcento}, {m.porRevisar, kAviso}, {m.atrasados, kError}}, fila), 1);
        auto* der = new QHBoxLayout;
        der->setSpacing(10);
        der->addStretch(1);
        if (m.atrasados > 0) {
            QStringList ini;
            for (size_t i = 0; i < m.nombresAtrasados.size() && i < 3; ++i)
                ini << conv::iniciales(conv::q(m.nombresAtrasados[i]));
            QStringList todos;
            for (const auto& n : m.nombresAtrasados) todos << conv::nombreCorto(conv::q(n));
            fila->setToolTip("Atrasados: " + todos.join(", "));
            der->addWidget(new ui::GrupoIniciales(ini, m.atrasados - static_cast<int>(ini.size()), fila));
            auto* cuenta = ui::etiqueta(conv::plural(m.atrasados, "atrasado", "atrasados"), "min", fila);
            cuenta->setWordWrap(false);
            der->addWidget(cuenta);
        } else {
            const bool hay = m.alCorriente + m.porRevisar > 0;
            auto* estadoMes = ui::etiqueta(m.futuro ? "Todavía no empieza" : hay ? "Todos al día" : "Sin entregas", "min", fila);
            estadoMes->setWordWrap(false);
            der->addWidget(estadoMes);
        }
        auto* dw = new QWidget(fila);
        dw->setLayout(der);
        dw->setMinimumWidth(200);  // ancho mínimo, no fijo: si el texto pide más, la columna crece
        h->addWidget(dw);
        t->cuerpo()->addWidget(fila);
    }
    return t;
}

QWidget* PantallaInicio::cola(const std::vector<sr::ResumenResidencia>& filas, int64_t total) {
    auto* t = new ui::Tarjeta("Revisa primero estos documentos", "Ordenados por los que llevan más tiempo esperando.");
    if (total > 4) {
        auto* ver = ui::boton(QStringLiteral("Ver los %1").arg(total), "lnk");
        connect(ver, &QPushButton::clicked, this, [this] { emit abrirSeguimiento({EstadoSeguimiento::PorRevisar, 0, false}); });
        t->setAccion(ver);
    }
    if (filas.empty()) {
        t->cuerpo()->addWidget(ui::etiqueta("No hay documentos esperando revisión. Buen trabajo.", "sub", t));
        return t;
    }
    int n = 0;
    for (const auto& r : filas) {
        if (n++ == 4) break;
        if (n > 1) {
            auto* l = new QFrame(t);
            l->setProperty("rol", "linea");
            l->setFixedHeight(1);
            t->cuerpo()->addWidget(l);
        }
        auto* w = new QWidget(t);
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(0, 12, 0, 12);
        h->setSpacing(14);
        const QString nombre = conv::q(r.nombre);
        h->addWidget(new ui::Iniciales(conv::iniciales(nombre), 40, kSup2, kMarino, w, kBorde));
        auto* v = new QVBoxLayout;
        v->setSpacing(1);
        v->addWidget(ui::etiqueta(conv::q(r.formatoEnEspera) + " · " + conv::nombreCorto(nombre), "fuerte", w));
        v->addWidget(ui::etiqueta(conv::carreraCorta(r.carrera) + " · " + conv::q(r.etapaActual), "sub", w));
        h->addLayout(v, 1);
        auto* dias = ui::etiqueta(r.diasEsperando == 0 ? QStringLiteral("Llegó hoy")
                                                       : conv::plural(r.diasEsperando, "día", "días") + " esperando",
                                  r.diasEsperando > 5 ? "diasTarde" : "dias", w);
        dias->setWordWrap(false);
        h->addWidget(dias);
        auto* b = ui::boton("Revisar", "osc", {}, w);
        const int64_t id = r.residenciaId;
        connect(b, &QPushButton::clicked, this, [this, id] { emit abrirSeguimiento({EstadoSeguimiento::PorRevisar, id, false}); });
        h->addWidget(b);
        t->cuerpo()->addWidget(w);
    }
    return t;
}

QWidget* PantallaInicio::fechas(const std::vector<sr::FechaActividad>& proximas) {
    auto* t = new ui::Tarjeta("Próximas fechas", "Lo que viene en el calendario del periodo.");
    t->setMinimumWidth(330);
    t->cuerpo()->setSpacing(10);
    if (proximas.empty()) t->cuerpo()->addWidget(ui::etiqueta("No hay fechas próximas en este periodo.", "sub", t));
    bool primera = true;
    for (const auto& f : proximas) {
        auto* w = new QFrame(t);
        w->setProperty("rol", primera ? "fechaPronto" : "fechaItem");
        // Sin alto fijo: el alto sale del texto (el título puede ocupar dos o tres líneas).
        w->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
        w->setAttribute(Qt::WA_StyledBackground);
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(12, 12, 12, 12);
        h->setSpacing(14);
        const QDate d = conv::fecha(f.fecha);
        auto* dia = new QFrame(w);
        dia->setProperty("rol", "dia");
        dia->setAttribute(Qt::WA_StyledBackground);
        dia->setFixedSize(56, 54);
        auto* dv = new QVBoxLayout(dia);
        dv->setContentsMargins(0, 4, 0, 4);
        dv->setSpacing(0);
        auto* n = ui::etiqueta(QString::number(d.day()), "diaNum", dia);
        n->setAlignment(Qt::AlignCenter);
        auto* m = ui::etiqueta(conv::mesesCortos()[d.month() - 1].toUpper(), "diaMes", dia);
        m->setAlignment(Qt::AlignCenter);
        dv->addWidget(n);
        dv->addWidget(m);
        h->addWidget(dia);
        auto* v = new QVBoxLayout;
        v->setSpacing(1);
        v->addWidget(ui::etiqueta(conv::q(f.descripcion), "fuerte", w));
        const qint64 faltan = ctx_->hoy.daysTo(d);
        v->addWidget(ui::etiqueta((faltan == 0 ? QStringLiteral("Hoy") : "En " + conv::plural(int(faltan), "día", "días")) +
                                      " · " + conv::q(f.tipo),
                                  "sub", w));
        h->addLayout(v, 1);
        t->cuerpo()->addWidget(w);
        primera = false;
    }
    t->cuerpo()->addStretch(1);
    return t;
}
