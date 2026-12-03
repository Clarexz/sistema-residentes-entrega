#include "pantallas/reportes/PantallaReportes.h"

#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QStyle>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

#include "nucleo/Estilo.h"
#include "nucleo/Iconos.h"
#include "widgets/Buscador.h"
#include "widgets/Widgets.h"

namespace {
struct Info {
    sr::TipoReporte tipo;
    const char* titulo;
    const char* texto;
    const char* icono;
};
const Info kReportes[] = {
    {sr::TipoReporte::Avances, "Avance de residentes", "Etapa y documentos de cada residente del periodo.", "file-check"},
    {sr::TipoReporte::Documentos, "Documentos entregados", "Cada entrega con su versión y estado.", "file-text"},
    {sr::TipoReporte::Alumnos, "Estudiantes", "Alumnos registrados con su carrera y contacto.", "users"},
    {sr::TipoReporte::Proyectos, "Proyectos", "Proyectos del periodo con empresa y asesor.", "briefcase"},
};
}  // namespace

PantallaReportes::PantallaReportes(Contexto* ctx, QWidget* padre) : PantallaBase(ctx, padre) {
    auto* raiz = new QVBoxLayout(this);
    raiz->setContentsMargins(0, 0, 10, 0);
    raiz->setSpacing(20);
    raiz->addWidget(ui::encabezado("Reportes", "Elige un reporte para verlo y llevártelo a Excel en CSV.",
                                   crearBuscador("Buscar alumno, proyecto o documento"), this));

    auto* fila = new QHBoxLayout;
    fila->setSpacing(16);
    for (const auto& r : kReportes) {
        auto* b = new QPushButton(this);
        b->setProperty("rol", "tarjetaReporte");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(118);
        auto* v = new QVBoxLayout(b);
        v->setContentsMargins(18, 16, 18, 16);
        v->setSpacing(6);
        v->addWidget(ui::cajaIcono(r.icono, "", 38, b));
        auto* t = ui::etiqueta(r.titulo, "fuerte", b);
        t->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto* s = ui::etiqueta(r.texto, "min", b);
        s->setAttribute(Qt::WA_TransparentForMouseEvents);
        v->addWidget(t);
        v->addWidget(s);
        ui::sombra(b);
        tarjetas_ << b;
        const sr::TipoReporte tipo = r.tipo;
        connect(b, &QPushButton::clicked, this, [this, tipo] { abrir(tipo); });
        fila->addWidget(b, 1);
    }
    raiz->addLayout(fila);

    auto* t = new ui::Tarjeta;
    auto* cab = new QHBoxLayout;
    auto* tv = new QVBoxLayout;
    tv->setSpacing(2);
    titulo_ = ui::etiqueta("", "tituloSeccion", t);
    sub_ = ui::etiqueta("", "subSeccion", t);
    tv->addWidget(titulo_);
    tv->addWidget(sub_);
    cab->addLayout(tv, 1);
    exportar_ = ui::boton("Exportar CSV", "prim", "download", t);
    connect(exportar_, &QPushButton::clicked, this, &PantallaReportes::exportar);
    cab->addWidget(exportar_, 0, Qt::AlignTop);
    t->cuerpo()->addLayout(cab);
    t->cuerpo()->addSpacing(14);
    tabla_ = new QTableWidget(t);
    tabla_->setProperty("rol", "tabla");
    tabla_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tabla_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tabla_->verticalHeader()->hide();
    tabla_->setShowGrid(false);
    tabla_->setAlternatingRowColors(true);
    tabla_->horizontalHeader()->setStretchLastSection(true);
    tabla_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    tabla_->verticalHeader()->setDefaultSectionSize(38);
    t->cuerpo()->addWidget(tabla_, 1);
    raiz->addWidget(t, 1);
}

void PantallaReportes::recargar() { abrir(tipo_); }

void PantallaReportes::abrir(sr::TipoReporte tipo) {
    tipo_ = tipo;
    for (int i = 0; i < tarjetas_.size(); ++i) {
        // El estado va en una propiedad (no en :checked) para que el QSS alcance a las etiquetas internas.
        auto* b = tarjetas_[i];
        b->setChecked(kReportes[i].tipo == tipo);
        b->setProperty("activa", kReportes[i].tipo == tipo);
        QList<QWidget*> todos = b->findChildren<QWidget*>();
        todos << b;
        for (auto* w : todos) {
            w->style()->unpolish(w);
            w->style()->polish(w);
        }
    }
    auto r = ctx_->backend->reportes->generar(ctx_->sesion, tipo, ctx_->periodoStd());
    tabla_->clear();
    if (!r.ok) {
        titulo_->setText("No se pudo generar el reporte");
        sub_->setText(conv::q(r.mensaje));
        exportar_->setEnabled(false);
        tabla_->setRowCount(0);
        tabla_->setColumnCount(0);
        return;
    }
    actual_ = r.valor;
    titulo_->setText(conv::q(actual_.titulo));
    sub_->setText(conv::plural(int(actual_.filas.size()), "fila", "filas") + " · " + conv::periodoBonito(ctx_->periodo));
    exportar_->setEnabled(!actual_.filas.empty());
    tabla_->setColumnCount(int(actual_.columnas.size()));
    QStringList cab;
    for (const auto& c : actual_.columnas) cab << conv::q(c);
    tabla_->setHorizontalHeaderLabels(cab);
    tabla_->setRowCount(int(actual_.filas.size()));
    for (int f = 0; f < int(actual_.filas.size()); ++f)
        for (int c = 0; c < int(actual_.filas[f].size()); ++c)
            tabla_->setItem(f, c, new QTableWidgetItem(conv::q(actual_.filas[f][c])));
    tabla_->resizeColumnsToContents();
}

void PantallaReportes::exportar() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" +
                         conv::q(actual_.titulo).replace(' ', '_') + ".csv";
    const QString ruta = QFileDialog::getSaveFileName(this, "Guardar reporte", base, "CSV (*.csv)");
    if (ruta.isEmpty()) return;
    QFile f(ruta);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit aviso("No se pudo guardar el archivo. Revisa que no esté abierto en Excel.");
        return;
    }
    // BOM para que Excel abra bien los acentos.
    f.write("\xEF\xBB\xBF");
    QTextStream out(&f);
    auto celda = [](const std::string& s) {
        QString v = conv::q(s);
        v.replace('"', "\"\"");
        return "\"" + v + "\"";
    };
    QStringList linea;
    for (const auto& c : actual_.columnas) linea << celda(c);
    out << linea.join(',') << "\r\n";
    for (const auto& fila : actual_.filas) {
        linea.clear();
        for (const auto& c : fila) linea << celda(c);
        out << linea.join(',') << "\r\n";
    }
    emit aviso("Reporte guardado en " + ruta);
}
