#pragma once
// Formulario genérico para altas y cambios (estudiantes, asesores, proyectos, fechas, usuarios...).
// Se muestra como un panel de 420 px que entra por la derecha de la ventana principal, sobre un velo
// marino semitransparente (docs/diseno-interfaz.md). Cada campo lleva su etiqueta visible; la validación
// de obligatorios sale bajo cada campo y el error del backend (Result::mensaje) arriba de los botones.
// `exec()` espera con un bucle local y regresa QDialog::Accepted o QDialog::Rejected, igual que un diálogo.
// Cierran el panel: Esc, clic en el velo, la X y "Cancelar". Mientras está abierto, el resto de la
// ventana queda deshabilitado (ni teclado, ni Tab, ni atajos llegan debajo).
#include <QDialog>
#include <QEventLoop>
#include <QMap>
#include <QPointer>
#include <QVariant>
#include <QWidget>
#include <functional>

class QFrame;
class QLabel;
class QPropertyAnimation;

struct Campo {
    enum class Tipo { Texto, Opciones, Fecha, Contrasena, TextoLargo, Numero };
    QString clave;
    QString etiqueta;
    Tipo tipo = Tipo::Texto;
    QString valor;  // inicial (en Opciones, el valor de la opción elegida)
    bool obligatorio = true;
    QString ayuda;  // placeholder
    QList<std::pair<QString, QString>> opciones;  // (texto, valor)
    bool soloLectura = false;
    // Solo para Numero: intervalo y decimales.
    double minimo = 0;
    double maximo = 100;
    int decimales = 0;
    // Mensaje bajo el campo si es obligatorio y está vacío (por omisión "Escribe <etiqueta>.").
    QString errorVacio;
};

class Formulario : public QWidget {
    Q_OBJECT
public:
    using Valores = QMap<QString, QString>;
    // `guardar` regresa vacío si salió bien o el mensaje de error para mostrar.
    // El panel se monta sobre la ventana de nivel superior de `padre`.
    Formulario(const QString& titulo, const QString& sub, QList<Campo> campos, const QString& textoGuardar,
               std::function<QString(const Valores&)> guardar, QWidget* padre = nullptr);
    ~Formulario() override;

    // Muestra el panel y espera hasta que se cierre.
    int exec();
    // Muestra el panel sin esperar (para capturas). `animar` = false lo deja ya en su sitio.
    void abrir(bool animar = true);
    // Cierra el panel sin guardar.
    void cerrar();

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    QList<Campo> campos_;
    QMap<QString, QWidget*> editores_;
    QMap<QString, QLabel*> errores_;
    QLabel* error_;
    QFrame* panel_;
    QWidget* primero_ = nullptr;
    QPointer<QPropertyAnimation> anim_;
    QEventLoop* bucle_ = nullptr;
    bool animado_ = false;
    bool cerrando_ = false;
    QList<std::pair<QPointer<QWidget>, Qt::FocusPolicy>> bloqueados_;
    int resultado_ = QDialog::Rejected;
    std::function<QString(const Valores&)> guardar_;
    static constexpr int kAncho = 420;

    void intentar();
    void terminar(int resultado);
    void acomodar();
    void bloquearFondo(bool bloquear);
};
