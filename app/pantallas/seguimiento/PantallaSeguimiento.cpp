#include "pantallas/seguimiento/PantallaSeguimiento.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

#include "nucleo/Estilo.h"
#include "nucleo/Iconos.h"
#include "pantallas/seguimiento/SiguientePaso.h"
#include "widgets/Buscador.h"
#include "widgets/Formulario.h"
#include "widgets/Widgets.h"

using namespace estilo;
using sr::EstadoDoc;
using sr::EstadoSeguimiento;

namespace {
QFrame* linea(QWidget* p) {
    auto* l = new QFrame(p);
    l->setProperty("rol", "linea");
    l->setFixedHeight(1);
    return l;
}
}  // namespace

PantallaSeguimiento::PantallaSeguimiento(Contexto* ctx, QWidget* padre) : PantallaBase(ctx, padre) {
    auto* raiz = new QVBoxLayout(this);
    raiz->setContentsMargins(0, 0, 0, 0);
    raiz->setSpacing(18);

    raiz->addWidget(ui::encabezado("Seguimiento", "Elige un residente para ver su expediente y lo que falta por hacer.",
                                   crearBuscador("Buscar por nombre o número de control"), this));

    // ---- Filtros (fijos)
    auto* filtros = new QHBoxLayout;
    filtros->setSpacing(12);
    auto* tabs = new QFrame(this);
    tabs->setProperty("rol", "pestanas");
    tabs->setAttribute(Qt::WA_StyledBackground);
    auto* th = new QHBoxLayout(tabs);
    th->setContentsMargins(5, 5, 5, 5);
    th->setSpacing(4);
    pestanas_ = new QButtonGroup(this);
    for (auto e : {EstadoSeguimiento::Todos, EstadoSeguimiento::PorRevisar, EstadoSeguimiento::ConCorrecciones,
                   EstadoSeguimiento::SinEntregar, EstadoSeguimiento::Terminado}) {
        auto* b = new QPushButton(conv::textoSeguimiento(e), tabs);
        b->setProperty("rol", "pestana");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        pestanas_->addButton(b);
        botonesEstado_[e] = b;
        th->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, e] {
            estado_ = e;
            seleccion_ = 0;
            cargarLista();
        });
    }
    tabs->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);  // las pestañas no se aprietan: ceden los selectores
    filtros->addWidget(tabs);

    carrera_ = new QComboBox(this);
    carrera_->setProperty("rol", "selector");
    carrera_->addItem("Carrera: todas", "");
    carrera_->addItem("Ing. Industrial", "Ingeniería Industrial");
    carrera_->addItem("Ing. en TIC", "Ingeniería en Tecnologías de la Información y Comunicaciones");
    carrera_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    carrera_->setMinimumContentsLength(8);
    filtros->addWidget(carrera_);
    asesor_ = new QComboBox(this);
    asesor_->setProperty("rol", "selector");
    asesor_->addItem("Asesor: todos", QVariant::fromValue<qlonglong>(0));
    asesor_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    asesor_->setMinimumContentsLength(8);
    filtros->addWidget(asesor_);
    asesor_->setVisible(!ctx_->esAsesor());
    connect(carrera_, &QComboBox::currentIndexChanged, this, [this] { seleccion_ = 0; cargarLista(); });
    connect(asesor_, &QComboBox::currentIndexChanged, this, [this] { seleccion_ = 0; cargarLista(); });

    chipAtrasados_ = ui::boton("Solo atrasados  ✕", "chip", {}, this);
    chipAtrasados_->setVisible(false);
    connect(chipAtrasados_, &QPushButton::clicked, this, [this] {
        soloAtrasados_ = false;
        chipAtrasados_->hide();
        cargarLista();
    });
    filtros->addWidget(chipAtrasados_);
    filtros->addStretch(1);
    raiz->addLayout(filtros);

    // ---- Master-detail
    auto* md = new QHBoxLayout;
    md->setSpacing(20);

    auto* panelLista = new QFrame(this);
    panelLista->setProperty("rol", "panelLista");
    panelLista->setAttribute(Qt::WA_StyledBackground);
    panelLista->setFixedWidth(330);
    auto* lv = new QVBoxLayout(panelLista);
    lv->setContentsMargins(14, 16, 14, 14);
    lv->setSpacing(4);
    tituloLista_ = ui::etiqueta("", "tituloLista", panelLista);
    subLista_ = ui::etiqueta("", "subLista", panelLista);
    tituloLista_->setContentsMargins(8, 0, 8, 0);
    subLista_->setContentsMargins(8, 0, 8, 8);
    lv->addWidget(tituloLista_);
    lv->addWidget(subLista_);
    lista_ = new QListWidget(panelLista);
    lista_->setProperty("rol", "listaResidentes");
    lista_->setFrameShape(QFrame::NoFrame);
    lista_->setSpacing(2);
    lista_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lista_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    connect(lista_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* it) {
        for (int i = 0; i < lista_->count(); ++i)
            if (auto* w = lista_->itemWidget(lista_->item(i))) {
                w->setProperty("sel", lista_->item(i) == it);
                w->style()->unpolish(w);
                w->style()->polish(w);
                for (auto* c : w->findChildren<QWidget*>()) {
                    c->style()->unpolish(c);
                    c->style()->polish(c);
                }
            }
        if (it) {
            const int64_t id = it->data(Qt::UserRole).toLongLong();
            if (id != seleccion_) documentoSel_ = 0;  // otro residente: vuelve el documento del siguiente paso
            mostrar(id);
        }
    });
    lv->addWidget(lista_, 1);
    md->addWidget(panelLista);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setProperty("rol", "scroll");
    auto* cont = new QWidget;
    cont->setProperty("rol", "fondo");
    detalle_ = new QVBoxLayout(cont);
    detalle_->setContentsMargins(0, 0, 10, 10);
    detalle_->setSpacing(20);
    scroll->setWidget(cont);
    md->addWidget(scroll, 1);
    raiz->addLayout(md, 1);
}

void PantallaSeguimiento::abrir(const DestinoSeguimiento& d) {
    estado_ = d.estado;
    soloAtrasados_ = d.soloAtrasados;
    if (d.residenciaId != seleccion_) documentoSel_ = 0;
    seleccion_ = d.residenciaId;
    primeraVez_ = false;
    recargar();
}

void PantallaSeguimiento::recargar() {
    if (primeraVez_) {
        // Por omisión: si hay algo por revisar, se abre ahí; si no, en Todos.
        auto r = ctx_->backend->panel->resumen(ctx_->sesion, ctx_->periodoStd());
        estado_ = (r.ok && r.valor.porRevisar > 0) ? EstadoSeguimiento::PorRevisar : EstadoSeguimiento::Todos;
        primeraVez_ = false;
    }
    if (asesor_->count() == 1 && ctx_->puede(sr::Accion::VerAsesores)) {
        sr::Filtro f;
        f.porPagina = 200;
        if (auto ra = ctx_->backend->asesores->buscar(ctx_->sesion, f); ra.ok)
            for (const auto& a : ra.valor.elementos)
                asesor_->addItem(conv::nombreCorto(conv::q(a.nombre)), QVariant::fromValue<qlonglong>(a.id));
    }
    chipAtrasados_->setVisible(soloAtrasados_);
    cargarLista();
}

void PantallaSeguimiento::cargarLista() {
    auto& be = *ctx_->backend;
    // Contadores de las pestañas
    if (auto r = be.panel->resumen(ctx_->sesion, ctx_->periodoStd()); r.ok) {
        const auto& p = r.valor;
        auto poner = [&](EstadoSeguimiento e, int n) {
            botonesEstado_[e]->setText(conv::textoSeguimiento(e) + QStringLiteral("  %1").arg(n));
        };
        poner(EstadoSeguimiento::Todos, p.activos + p.terminados);
        poner(EstadoSeguimiento::PorRevisar, p.porRevisar);
        poner(EstadoSeguimiento::ConCorrecciones, p.conCorrecciones);
        poner(EstadoSeguimiento::SinEntregar, p.sinEntregar);
        poner(EstadoSeguimiento::Terminado, p.terminados);
    }
    botonesEstado_[estado_]->setChecked(true);

    sr::FiltroSeguimiento f;
    f.periodo = ctx_->periodoStd();
    f.estado = estado_;
    f.carrera = conv::s(carrera_->currentData().toString());
    f.asesorId = asesor_->currentData().toLongLong();
    f.base.porPagina = 500;
    auto r = be.residencias->buscar(ctx_->sesion, f);

    lista_->blockSignals(true);
    lista_->clear();
    lista_->blockSignals(false);
    std::vector<sr::ResumenResidencia> filas;
    if (r.ok)
        for (const auto& x : r.valor.elementos)
            if (!soloAtrasados_ || x.atrasado) filas.push_back(x);

    const QString nombreEstado = conv::textoSeguimiento(estado_).toLower();
    tituloLista_->setText(soloAtrasados_ ? conv::plural(int(filas.size()), "residente atrasado", "residentes atrasados")
                          : estado_ == EstadoSeguimiento::Todos
                              ? conv::plural(int(filas.size()), "residente", "residentes") + " este periodo"
                              : conv::plural(int(filas.size()), "residente", "residentes") + " · " + nombreEstado);
    subLista_->setText(!r.ok ? conv::q(r.mensaje)
                       : estado_ == EstadoSeguimiento::PorRevisar ? "El primero lleva más tiempo esperando."
                       : filas.empty()                            ? "Nadie en esta lista por ahora."
                                                                  : "Pulsa uno para abrir su expediente.");

    QListWidgetItem* elegir = nullptr;
    for (const auto& x : filas) {
        auto* it = new QListWidgetItem(lista_);
        it->setData(Qt::UserRole, QVariant::fromValue<qlonglong>(x.residenciaId));
        auto* w = new QFrame;
        w->setProperty("rol", "filaResidente");
        w->setAttribute(Qt::WA_StyledBackground);
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(11, 10, 11, 10);
        h->setSpacing(10);
        const QString nombre = conv::q(x.nombre);
        auto* ini = ui::etiqueta(conv::iniciales(nombre), "iniLista", w);
        ini->setFixedSize(36, 36);
        ini->setAlignment(Qt::AlignCenter);
        h->addWidget(ini, 0, Qt::AlignTop);
        auto* v = new QVBoxLayout;
        v->setSpacing(1);
        v->addWidget(ui::etiqueta(conv::nombreCorto(nombre), "nomLista", w));
        v->addWidget(ui::etiqueta(conv::q(x.matricula) + " · " + conv::carreraCorta(x.carrera), "matLista", w));
        QString que;
        if (!x.formatoEnEspera.empty())
            que = conv::q(x.formatoEnEspera) + " · espera hace " + conv::plural(x.diasEsperando, "día", "días");
        else if (x.estado == EstadoSeguimiento::ConCorrecciones) que = "Corrigiendo un documento";
        else if (x.estado == EstadoSeguimiento::Terminado) que = "Terminó sus entregas";
        else que = "Le faltan documentos";
        if (x.atrasado) que += " · atrasado";
        v->addWidget(ui::etiqueta(que, x.atrasado ? "queListaAtr" : "queLista", w));
        h->addLayout(v, 1);
        it->setSizeHint(QSize(280, 78));
        lista_->setItemWidget(it, w);
        if (x.residenciaId == seleccion_) elegir = it;
    }
    if (!elegir && lista_->count() > 0) elegir = lista_->item(0);
    if (elegir) {
        lista_->setCurrentItem(elegir);
        lista_->scrollToItem(elegir);
    } else {
        ui::limpiar(detalle_);
        auto* t = new ui::Tarjeta("Sin residentes en esta lista", "Cambia de pestaña o quita los filtros para ver a otros residentes.");
        detalle_->addWidget(t);
        detalle_->addStretch(1);
    }
}

bool PantallaSeguimiento::mostrarError(const std::string& mensaje) {
    QMessageBox::warning(this, "Seguimiento", conv::q(mensaje));
    return false;
}

void PantallaSeguimiento::mostrar(int64_t residenciaId) {
    seleccion_ = residenciaId;
    auto& be = *ctx_->backend;
    const auto& s = ctx_->sesion;
    exp_ = {};
    auto rr = be.residencias->obtener(s, residenciaId);
    ui::limpiar(detalle_);
    if (!rr.ok) {
        detalle_->addWidget(ui::etiqueta(conv::q(rr.mensaje), "sub", this));
        return;
    }
    exp_.res = rr.valor;
    if (auto a = be.alumnos->obtener(s, exp_.res.matricula); a.ok) exp_.alumno = a.valor;
    if (auto p = be.proyectos->obtener(s, exp_.res.proyectoId); p.ok) exp_.proyecto = p.valor;
    auto nombreAsesor = [&](int64_t id) -> QString {
        if (id == 0) return "Sin asignar";
        auto a = be.asesores->obtener(s, id);
        return a.ok ? conv::nombreCorto(conv::q(a.valor.nombre)) : QStringLiteral("—");
    };
    exp_.asesorInterno = nombreAsesor(exp_.res.asesorInternoId);
    exp_.asesorExterno = nombreAsesor(exp_.res.asesorExternoId);
    if (auto t = be.documentos->tipos(s); t.ok) exp_.tipos = t.valor;
    if (auto e = be.documentos->entregas(s, residenciaId); e.ok) exp_.entregas = e.valor;
    if (auto ev = be.evaluaciones->porResidencia(s, residenciaId); ev.ok) exp_.evaluaciones = ev.valor;
    if (auto f = be.residencias->fechas(s, 0, exp_.res.periodo); f.ok) exp_.fechas = f.valor;
    if (auto f = be.residencias->fechas(s, residenciaId, exp_.res.periodo); f.ok)
        for (const auto& x : f.valor)
            if (x.residenciaId == residenciaId) exp_.fechas.push_back(x);

    // Documento elegido por omisión: el del siguiente paso o el último entregado.
    if (documentoSel_ == 0 || std::none_of(exp_.entregas.begin(), exp_.entregas.end(),
                                           [&](auto& x) { return x.tipoDocumentoId == documentoSel_; }))
        documentoSel_ = 0;

    detalle_->addWidget(armarExpediente());
    detalle_->addWidget(armarPaso());
    detalle_->addWidget(armarCalificaciones());
    detalle_->addWidget(armarDocumentos());
    detalle_->addWidget(armarHistorial());
    detalle_->addStretch(1);
}

QWidget* PantallaSeguimiento::armarExpediente() {
    auto* t = new ui::Tarjeta;
    auto* h = new QHBoxLayout;
    h->setSpacing(18);
    const QString nombre = conv::q(exp_.alumno.nombre);
    h->addWidget(new ui::Iniciales(conv::iniciales(nombre), 58, kMarino, Qt::white, t), 0, Qt::AlignTop);
    auto* v = new QVBoxLayout;
    v->setSpacing(2);
    v->addWidget(ui::etiqueta(conv::q(exp_.alumno.matricula) + " · " + conv::carreraCorta(exp_.alumno.carrera), "mono", t));
    v->addWidget(ui::etiqueta(nombre, "nombreExp", t));
    v->addWidget(ui::etiqueta(conv::q(exp_.proyecto.clave) + " · " + conv::q(exp_.proyecto.titulo) + " · " +
                                  conv::q(exp_.proyecto.empresa),
                              "sub", t));
    h->addLayout(v, 1);
    auto* a = new QVBoxLayout;
    a->setSpacing(2);
    auto* at = ui::etiqueta("Asesores", "min", t);
    at->setAlignment(Qt::AlignRight);
    a->addWidget(at);
    auto* ai = ui::etiqueta("<b>" + exp_.asesorInterno + "</b> interno", "sub", t);
    auto* ae = ui::etiqueta("<b>" + exp_.asesorExterno + "</b> externo", "sub", t);
    ai->setAlignment(Qt::AlignRight);
    ae->setAlignment(Qt::AlignRight);
    a->addWidget(ai);
    a->addWidget(ae);
    h->addLayout(a);
    t->cuerpo()->addLayout(h);

    // Etapas: las del catálogo de formatos, en orden, más el cierre.
    QStringList etapas;
    for (const auto& x : exp_.tipos)
        if (!etapas.contains(conv::q(x.etapa))) etapas << conv::q(x.etapa);
    etapas << "Cierre";
    const int actual = static_cast<int>(etapas.indexOf(conv::q(exp_.res.etapaActual)));
    t->cuerpo()->addSpacing(18);
    if (actual >= 0) {
        t->cuerpo()->addWidget(new ui::BarraEtapas(etapas, actual, t));
    } else {
        t->cuerpo()->addWidget(ui::etiqueta("Etapa actual: <b>" + conv::q(exp_.res.etapaActual) + "</b>", "sub", t));
    }
    return t;
}

QWidget* PantallaSeguimiento::armarPaso() {
    paso::Entrada e;
    e.sesion = ctx_->sesion;
    e.residencia = exp_.res;
    e.nombreAlumno = conv::s(conv::primerNombre(conv::q(exp_.alumno.nombre)));
    e.tipos = exp_.tipos;
    e.entregas = exp_.entregas;
    e.evaluaciones = exp_.evaluaciones;
    e.fechas = exp_.fechas;
    e.hoy = conv::s(ctx_->hoy.toString(Qt::ISODate));
    const paso::SiguientePaso p = paso::calcular(e);
    if (documentoSel_ == 0) documentoSel_ = p.tipoDocumentoId;

    auto* w = new QFrame;
    w->setProperty("rol", p.alDia ? "pasoAlDia" : "paso");
    w->setAttribute(Qt::WA_StyledBackground);
    ui::sombra(w);
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(22, 22, 22, 22);
    h->setSpacing(18);
    auto* num = new QLabel(w);
    num->setProperty("rol", "pasoIcono");
    num->setFixedSize(52, 52);
    num->setAlignment(Qt::AlignCenter);
    num->setPixmap(iconos::pixmap(p.alDia ? "square-check-big" : "file-check", kMarino, 26, devicePixelRatioF()));
    h->addWidget(num, 0, Qt::AlignTop);

    auto* v = new QVBoxLayout;
    v->setSpacing(4);
    v->addWidget(ui::etiqueta(p.alDia ? "SIN PENDIENTES" : "TU SIGUIENTE PASO", "pasoEti", w));
    v->addWidget(ui::etiqueta(conv::q(p.titulo), "pasoTitulo", w));
    v->addWidget(ui::etiqueta(conv::q(p.texto), "pasoTexto", w));

    const sr::EntregaDocumento* ent = nullptr;
    for (const auto& x : exp_.entregas)
        if (x.id == p.entregaId) ent = &x;
    if (ent) {
        auto* arch = new QFrame(w);
        arch->setProperty("rol", "pasoArchivo");
        arch->setAttribute(Qt::WA_StyledBackground);
        auto* ah = new QHBoxLayout(arch);
        ah->setContentsMargins(12, 10, 12, 10);
        ah->setSpacing(12);
        auto* ico = new QLabel(arch);
        ico->setPixmap(iconos::pixmap("file", Qt::white, 20, devicePixelRatioF()));
        ah->addWidget(ico);
        auto* av = new QVBoxLayout;
        av->setSpacing(0);
        av->addWidget(ui::etiqueta(conv::q(ent->nombreArchivo), "pasoArchNombre", arch));
        av->addWidget(ui::etiqueta(QStringLiteral("versión %1 · %2 · %3 · huella SHA-256 guardada")
                                       .arg(ent->version)
                                       .arg(conv::fechaCorta(ent->fechaEntrega), conv::tamano(ent->tamanoBytes)),
                                   "pasoArchDato", arch));
        ah->addLayout(av, 1);
        if (std::find(p.acciones.begin(), p.acciones.end(), paso::Accion::AbrirArchivo) != p.acciones.end()) {
            auto* b = ui::boton("Abrir archivo", "secOsc", {}, arch);
            const int64_t id = ent->id;
            connect(b, &QPushButton::clicked, this, [this, id] { abrirArchivo(id); });
            ah->addWidget(b);
        }
        v->addSpacing(10);
        v->addWidget(arch);
    }

    auto* acc = new QHBoxLayout;
    acc->setSpacing(10);
    for (auto a : p.acciones) {
        QPushButton* b = nullptr;
        switch (a) {
            case paso::Accion::Aprobar: {
                const auto t = std::find_if(exp_.tipos.begin(), exp_.tipos.end(),
                                             [&](auto& x) { return x.id == p.tipoDocumentoId; });
                b = ui::boton("Aprobar " + (t != exp_.tipos.end() ? conv::q(t->clave) : QString("documento")), "primGrande", {}, w);
                const int64_t id = p.entregaId;
                connect(b, &QPushButton::clicked, this, [this, id] { cambiarEstado(id, EstadoDoc::Completado); });
                break;
            }
            case paso::Accion::PedirCorrecciones: {
                b = ui::boton("Pedir correcciones", "secOscGrande", {}, w);
                const int64_t id = p.entregaId;
                connect(b, &QPushButton::clicked, this, [this, id] { pedirCorrecciones(id); });
                break;
            }
            case paso::Accion::Subir: {
                b = ui::boton("Subir nueva versión", "primGrande", {}, w);
                const int64_t t = p.tipoDocumentoId;
                connect(b, &QPushButton::clicked, this, [this, t] { subir(t); });
                break;
            }
            case paso::Accion::Calificar: {
                b = ui::boton("Capturar calificación", "primGrande", {}, w);
                const int n = p.numeroEvaluacion;
                connect(b, &QPushButton::clicked, this, [this, n] { calificar(n); });
                break;
            }
            default: break;
        }
        if (b) acc->addWidget(b);
    }
    acc->addStretch(1);
    if (!p.acciones.empty()) {
        v->addSpacing(12);
        v->addLayout(acc);
    }
    h->addLayout(v, 1);
    return w;
}

QWidget* PantallaSeguimiento::armarCalificaciones() {
    auto* t = new ui::Tarjeta("Calificaciones", "Las captura el asesor asignado en cada una de las tres evaluaciones.");
    auto* h = new QHBoxLayout;
    h->setSpacing(14);
    const QString hoy = ctx_->hoy.toString(Qt::ISODate);
    for (int n = 1; n <= 3; ++n) {
        const sr::Evaluacion* ev = nullptr;
        for (const auto& x : exp_.evaluaciones)
            if (x.numero == n && (!ev || x.fecha > ev->fecha)) ev = &x;
        std::string cierre;
        for (const auto& f : exp_.fechas)
            if (f.numeroEvaluacion == n) cierre = f.fecha;
        const int faltan = cierre.empty() ? 999 : int(ctx_->hoy.daysTo(conv::fecha(cierre)));

        auto* c = new QFrame(t);
        c->setAttribute(Qt::WA_StyledBackground);
        auto* v = new QVBoxLayout(c);
        v->setContentsMargins(16, 16, 16, 16);
        v->setSpacing(10);
        v->addWidget(ui::etiqueta(QStringLiteral("%1ª evaluación").arg(n), "evNum", c));
        if (ev) {
            c->setProperty("rol", "ev");
            v->addWidget(ui::etiqueta(QStringLiteral("%1 <span style='font-size:14px;color:#7A86A0;font-weight:400'>/ 100</span>")
                                          .arg(ev->calificacion, 0, 'f', 0),
                                      "evCal", c));
            v->addWidget(new ui::BarraValor(ev->calificacion, c));
            v->addWidget(ui::etiqueta("Calificada el " + conv::fechaCorta(ev->fecha), "min", c));
        } else if (faltan >= 0 && faltan <= 14) {
            c->setProperty("rol", "evProx");
            v->addWidget(ui::etiqueta("Falta calificar", "evTexto", c));
            v->addWidget(new ui::BarraValor(0, c));
            v->addWidget(ui::etiqueta("Cierra el " + conv::fechaCorta(cierre) + " · en " + conv::plural(faltan, "día", "días"), "evAviso", c));
        } else if (faltan < 0) {
            c->setProperty("rol", "evProx");
            v->addWidget(ui::etiqueta("Sin calificar", "evTexto", c));
            v->addWidget(new ui::BarraValor(0, c));
            v->addWidget(ui::etiqueta("Cerró el " + conv::fechaCorta(cierre), "evAviso", c));
        } else {
            c->setProperty("rol", "evFalta");
            v->addWidget(ui::etiqueta("Aún no toca", "evApagado", c));
            v->addWidget(new ui::BarraValor(0, c));
            v->addWidget(ui::etiqueta(cierre.empty() ? QStringLiteral("Sin fecha") : conv::fechaCorta(cierre), "min", c));
        }
        h->addWidget(c, 1);
        Q_UNUSED(hoy);
    }
    t->cuerpo()->addLayout(h);
    return t;
}

QWidget* PantallaSeguimiento::armarDocumentos() {
    const QString nombre = conv::primerNombre(conv::q(exp_.alumno.nombre));
    int obligatorios = 0, entregados = 0;
    for (const auto& x : exp_.tipos)
        if (x.obligatorio) {
            ++obligatorios;
            if (std::any_of(exp_.entregas.begin(), exp_.entregas.end(), [&](auto& e) { return e.tipoDocumentoId == x.id; }))
                ++entregados;
        }
    auto* t = new ui::Tarjeta("Documentos de " + nombre,
                              QStringLiteral("%1 de %2 entregados. Pulsa uno para ver su historial.").arg(entregados).arg(obligatorios));
    if (ctx_->puede(sr::Accion::SubirDocumentos)) {
        auto* b = ui::boton("Subir documento", "sec", "download");
        connect(b, &QPushButton::clicked, this, [this] { subir(0); });
        t->setAccion(b);
    }
    bool primera = true;
    for (const auto& tipo : exp_.tipos) {
        const sr::EntregaDocumento* ent = nullptr;
        for (const auto& x : exp_.entregas)
            if (x.tipoDocumentoId == tipo.id) ent = &x;
        if (!ent && !tipo.obligatorio) continue;
        if (!primera) t->cuerpo()->addWidget(linea(t));
        primera = false;

        const int64_t tid = tipo.id;
        auto* fila = new ui::Clicable([this, tid] { elegirDocumento(tid); }, t);
        fila->setProperty("rol", tid == documentoSel_ ? "docSel" : "doc");
        auto* h = new QHBoxLayout(fila);
        h->setContentsMargins(10, 12, 10, 12);
        h->setSpacing(14);
        h->addWidget(ui::cajaIcono("file", "", 38, fila));
        auto* v = new QVBoxLayout;
        v->setSpacing(1);
        v->addWidget(ui::etiqueta(conv::q(tipo.clave) + "  " + conv::q(tipo.nombre), "fuerte", fila));
        QString dato;
        if (ent) {
            dato = QStringLiteral("versión %1 · %2").arg(ent->version).arg(conv::fechaCorta(ent->fechaEntrega));
        } else {
            std::string limite;
            for (const auto& f : exp_.fechas)
                if (f.tipoDocumentoId == tipo.id) limite = f.fecha;
            dato = limite.empty() ? QStringLiteral("Aún no se entrega") : "Se entrega antes del " + conv::fechaCorta(limite);
        }
        v->addWidget(ui::etiqueta(dato, "min", fila));
        h->addLayout(v, 1);
        const EstadoDoc est = ent ? ent->estado : EstadoDoc::Pendiente;
        auto* et = new ui::EtiquetaEstado(conv::textoEstado(est), conv::claseEstado(est), fila);
        auto* ew = new QWidget(fila);
        ew->setFixedWidth(150);
        auto* el = new QHBoxLayout(ew);
        el->setContentsMargins(0, 0, 0, 0);
        el->addWidget(et);
        el->addStretch(1);
        h->addWidget(ew);
        QString turno;
        const char* rolTurno = "min";
        switch (est) {
            case EstadoDoc::Entregado:
            case EstadoDoc::EnRevision:
                turno = ctx_->puede(sr::Accion::RevisarDocumentos) ? "Te toca revisarlo" : "En revisión";
                rolTurno = "turno";
                break;
            case EstadoDoc::ConCorrecciones: turno = nombre + " debe corregirlo"; break;
            case EstadoDoc::Completado: turno = "Nada pendiente"; break;
            default: turno = "Falta entregarlo"; break;
        }
        auto* tl = ui::etiqueta(turno, rolTurno, fila);
        tl->setMinimumWidth(130);  // se parte en dos renglones si hace falta, en vez de fijar un ancho
        tl->setMaximumWidth(160);
        tl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        h->addWidget(tl);
        if (ent && ctx_->puede(sr::Accion::VerDocumentos)) {
            auto* ab = ui::boton("Abrir", "sec", {}, fila);
            ab->setToolTip("Abrir el archivo de la versión " + QString::number(ent->version));
            const int64_t eid = ent->id;
            connect(ab, &QPushButton::clicked, this, [this, eid] { abrirArchivo(eid); });
            h->addWidget(ab);
        }
        t->cuerpo()->addWidget(fila);
    }
    return t;
}

QWidget* PantallaSeguimiento::armarHistorial() {
    const auto tipo = std::find_if(exp_.tipos.begin(), exp_.tipos.end(), [&](auto& x) { return x.id == documentoSel_; });
    if (tipo == exp_.tipos.end()) {
        auto* t = new ui::Tarjeta("Historial", "Pulsa un documento para ver sus versiones y lo que se le pidió cambiar.");
        return t;
    }
    auto* t = new ui::Tarjeta("Historial del " + conv::q(tipo->clave), "Cada versión y lo que se le pidió cambiar.");
    auto& be = *ctx_->backend;
    auto rv = be.documentos->versiones(ctx_->sesion, exp_.res.id, documentoSel_);
    if (!rv.ok || rv.valor.empty()) {
        t->cuerpo()->addWidget(ui::etiqueta("Este documento aún no tiene entregas.", "sub", t));
        return t;
    }
    const QString nombre = conv::primerNombre(conv::q(exp_.alumno.nombre));
    struct Evento {
        std::string fecha;
        QString titulo;
        QString clase;  // "" = texto, o clase de estado
        QString nota;
        int64_t entregaId = 0;  // versión que se puede abrir (0 = ninguna)
    };
    std::vector<Evento> evs;
    for (const auto& ver : rv.valor) {
        auto rh = be.documentos->historial(ctx_->sesion, ver.id);
        if (!rh.ok) continue;
        for (const auto& c : rh.valor) {
            if (c.estadoAnterior == EstadoDoc::Pendiente && c.estadoNuevo == EstadoDoc::Entregado) {
                evs.push_back({c.fecha, QStringLiteral("Se subió la versión %1").arg(ver.version), "", conv::q(ver.nombreArchivo), ver.id});
            } else if (c.estadoNuevo == EstadoDoc::ConCorrecciones) {
                evs.push_back({c.fecha, "Se pidieron correcciones", "obs", conv::q(c.observaciones), 0});
            } else if (c.estadoNuevo == EstadoDoc::Completado) {
                evs.push_back({c.fecha, "Aprobado", "ok", conv::q(c.observaciones), 0});
            } else if (c.estadoNuevo == EstadoDoc::EnRevision) {
                evs.push_back({c.fecha, "Se empezó a revisar", "", {}, 0});
            }
        }
    }
    std::sort(evs.begin(), evs.end(), [](auto& a, auto& b) { return a.fecha > b.fecha; });
    bool primera = true;
    for (const auto& e : evs) {
        if (!primera) t->cuerpo()->addWidget(linea(t));
        primera = false;
        auto* w = new QWidget(t);
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(0, 11, 0, 11);
        h->setSpacing(12);
        auto* f = ui::etiqueta(conv::fechaCorta(e.fecha), "monoFecha", w);
        f->setFixedWidth(64);
        h->addWidget(f, 0, Qt::AlignTop);
        auto* v = new QVBoxLayout;
        v->setSpacing(4);
        if (e.clase.isEmpty()) {
            v->addWidget(ui::etiqueta(e.titulo, "fuerte", w));
        } else {
            auto* eh = new QHBoxLayout;
            eh->addWidget(new ui::EtiquetaEstado(e.titulo, e.clase, w));
            eh->addStretch(1);
            v->addLayout(eh);
        }
        if (!e.nota.isEmpty()) v->addWidget(ui::etiqueta(e.clase.isEmpty() ? e.nota : "“" + e.nota + "”", e.clase.isEmpty() ? "min" : "cita", w));
        h->addLayout(v, 1);
        if (e.entregaId != 0 && ctx_->puede(sr::Accion::VerDocumentos)) {
            auto* ab = ui::boton("Abrir", "sec", {}, w);
            const int64_t eid = e.entregaId;
            connect(ab, &QPushButton::clicked, this, [this, eid] { abrirArchivo(eid); });
            h->addWidget(ab, 0, Qt::AlignTop);
        }
        t->cuerpo()->addWidget(w);
    }
    Q_UNUSED(nombre);
    return t;
}

void PantallaSeguimiento::elegirDocumento(int64_t tipoDocumentoId) {
    documentoSel_ = tipoDocumentoId;
    mostrar(seleccion_);
}

// ---------------------------------------------------------------------------
// Acciones

void PantallaSeguimiento::cambiarEstado(int64_t entregaId, EstadoDoc nuevo) {
    auto r = ctx_->backend->documentos->cambiarEstado(ctx_->sesion, entregaId, nuevo, "");
    if (!r.ok) {
        mostrarError(r.mensaje);
        return;
    }
    emit aviso(nuevo == EstadoDoc::Completado ? "Documento aprobado." : "Estado actualizado.");
    emit datosCambiaron();
    cargarLista();
}

void PantallaSeguimiento::pedirCorrecciones(int64_t entregaId) {
    Campo c{"obs", "Observaciones", Campo::Tipo::TextoLargo, {}, true,
            "Ej.: Falta el cronograma actualizado y la firma del asesor externo."};
    c.errorVacio = "Escribe qué debe cambiar antes de continuar.";
    Formulario f("¿Qué debe cambiar?", "Se lo mostraremos tal cual en el historial del documento. Sé específico.", {c},
                 "Pedir correcciones",
                 [this, entregaId](const Formulario::Valores& v) -> QString {
                     auto r = ctx_->backend->documentos->cambiarEstado(ctx_->sesion, entregaId, EstadoDoc::ConCorrecciones,
                                                                       conv::s(v["obs"]));
                     return r.ok ? QString() : conv::q(r.mensaje);
                 },
                 this);
    if (f.exec() == QDialog::Accepted) {
        emit aviso("Se pidieron correcciones.");
        emit datosCambiaron();
        cargarLista();
    }
}

void PantallaSeguimiento::subir(int64_t tipoDocumentoId) {
    int64_t tipo = tipoDocumentoId;
    if (tipo == 0) {
        // Elegir el formato
        Campo c{"tipo", "Formato", Campo::Tipo::Opciones};
        for (const auto& t : exp_.tipos) c.opciones.append({conv::q(t.clave) + " · " + conv::q(t.nombre), QString::number(t.id)});
        QString elegido;
        Formulario f("¿Qué formato vas a subir?", "Después elegirás el archivo.", {c}, "Elegir archivo",
                     [&elegido](const Formulario::Valores& v) -> QString {
                         elegido = v["tipo"];
                         return {};
                     },
                     this);
        if (f.exec() != QDialog::Accepted) return;
        tipo = elegido.toLongLong();
    }
    // La prueba de flujos (--prueba) no puede manejar el selector de archivos del sistema: le pasa la ruta.
    QString ruta = qApp->property("sr_archivo_prueba").toString();
    if (ruta.isEmpty())
        ruta = QFileDialog::getOpenFileName(this, "Elige el archivo que entregó el residente", {},
                                            "Documentos (*.pdf *.doc *.docx *.xls *.xlsx);;Todos (*.*)");
    if (ruta.isEmpty()) return;
    auto r = ctx_->backend->documentos->subir(ctx_->sesion, exp_.res.id, tipo, conv::s(ruta));
    if (!r.ok) {
        mostrarError(r.mensaje);
        return;
    }
    documentoSel_ = tipo;
    emit aviso(QStringLiteral("Se subió la versión %1 de %2.").arg(r.valor.version).arg(QFileInfo(ruta).fileName()));
    emit datosCambiaron();
    cargarLista();
}

void PantallaSeguimiento::abrirArchivo(int64_t entregaId) {
    auto r = ctx_->backend->documentos->rutaArchivo(ctx_->sesion, entregaId);
    if (!r.ok) {
        // Sin archivo en disco (documentos de ejemplo o archivo movido): se explica sin tono de falla.
        if (qApp->property("sr_prueba").toBool()) {
            emit aviso(conv::q(r.mensaje));
            return;
        }
        QMessageBox::information(this, "No se puede abrir el archivo", conv::q(r.mensaje));
        return;
    }
    if (qApp->property("sr_prueba").toBool()) return;  // la prueba no abre programas externos
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(conv::q(r.valor))))
        QMessageBox::information(this, "No se puede abrir el archivo",
                                 "El archivo existe, pero el sistema no encontró un programa para abrirlo.");
}

void PantallaSeguimiento::calificar(int numero) {
    Campo cal{"cal", "Calificación (0 a 100)", Campo::Tipo::Numero, "80"};
    cal.minimo = 0;
    cal.maximo = 100;
    cal.decimales = 0;
    Campo obs{"obs", "Observaciones", Campo::Tipo::TextoLargo, {}, false};
    QString calTxt, obsTxt;
    Formulario f(QStringLiteral("%1ª evaluación de %2").arg(numero).arg(conv::primerNombre(conv::q(exp_.alumno.nombre))),
                 "Captura la calificación del residente.", {cal, obs}, "Guardar calificación",
                 [&](const Formulario::Valores& v) -> QString {
                     calTxt = v["cal"];
                     obsTxt = v["obs"];
                     return {};
                 },
                 this);
    if (f.exec() != QDialog::Accepted) return;
    sr::Evaluacion e;
    e.residenciaId = exp_.res.id;
    e.numero = numero;
    e.asesorId = ctx_->sesion.asesorId;
    e.calificacion = calTxt.toDouble();
    e.observaciones = conv::s(obsTxt);
    e.fecha = conv::s(ctx_->hoy.toString(Qt::ISODate));
    auto r = ctx_->backend->evaluaciones->registrar(ctx_->sesion, e);
    if (!r.ok) {
        mostrarError(r.mensaje);
        return;
    }
    emit aviso("Calificación guardada.");
    emit datosCambiaron();
    mostrar(exp_.res.id);
}
