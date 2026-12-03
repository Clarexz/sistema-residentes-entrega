#pragma once
#include <QMap>

#include "pantallas/PantallaBase.h"

class QButtonGroup;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QVBoxLayout;

// Seguimiento (master-detail): filtros y lista de residentes fijos; solo se desplaza el
// expediente. Ver docs/diseno-interfaz.md, "Seguimiento".
class PantallaSeguimiento : public PantallaBase {
    Q_OBJECT
public:
    explicit PantallaSeguimiento(Contexto* ctx, QWidget* padre = nullptr);
    void recargar() override;
    void abrir(const DestinoSeguimiento& d);

private:
    void cargarLista();
    void mostrar(int64_t residenciaId);
    void elegirDocumento(int64_t tipoDocumentoId);

    // Acciones
    void cambiarEstado(int64_t entregaId, sr::EstadoDoc nuevo);
    void pedirCorrecciones(int64_t entregaId);
    void subir(int64_t tipoDocumentoId);
    void abrirArchivo(int64_t entregaId);
    void calificar(int numero);

    QWidget* armarExpediente();
    QWidget* armarPaso();
    QWidget* armarCalificaciones();
    QWidget* armarDocumentos();
    QWidget* armarHistorial();
    bool mostrarError(const std::string& mensaje);

    QButtonGroup* pestanas_;
    QMap<sr::EstadoSeguimiento, QPushButton*> botonesEstado_;
    QComboBox* carrera_;
    QComboBox* asesor_;
    QPushButton* chipAtrasados_;
    QLabel* tituloLista_;
    QLabel* subLista_;
    QListWidget* lista_;
    QVBoxLayout* detalle_;

    sr::EstadoSeguimiento estado_ = sr::EstadoSeguimiento::PorRevisar;
    bool soloAtrasados_ = false;
    int64_t seleccion_ = 0;
    int64_t documentoSel_ = 0;
    bool primeraVez_ = true;

    // Datos del expediente abierto
    struct Expediente {
        sr::Residencia res;
        sr::Alumno alumno;
        sr::Proyecto proyecto;
        QString asesorInterno, asesorExterno;
        std::vector<sr::TipoDocumento> tipos;
        std::vector<sr::EntregaDocumento> entregas;
        std::vector<sr::Evaluacion> evaluaciones;
        std::vector<sr::FechaActividad> fechas;
    } exp_;
};
