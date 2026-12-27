#pragma once /* zapobiega ponownej definicji (redefinition error) gdy np. glwidget importuje scene.h ktore w srodku ma
include glwidget */

#include <QOpenGLFunctions_1_1>
#include <QOpenGLWidget>
#include <QTimer>
#include <QSet>

#include "Model.h"
#include "./graphics/Mesh.h"

class QKeyEvent;
class QWheelEvent;
class QMouseEvent;


/**
 * @brief Glowny widget sceny, rysuje swiat i traktor klasycznym OpenGL 1.1 i obsluguje sterowanie.
 *
 * Dziedziczy po QOpenGLWidget (okno z kontekstem OpenGL) i po QOpenGLFunctions_1_1 (to wstrzykuje funkcje klasycznego
 * OpenGL, takie jak glBegin czy glRotatef). Petla gry to QTimer co 16 ms.
 */
class GLWidget : public QOpenGLWidget, protected QOpenGLFunctions_1_1
{
public:
    explicit GLWidget(QWidget* parent = nullptr);

protected:
    void initializeGL() override; // SetupRC z gl_template.c
    void resizeGL(int width, int height) override; // ChangeSize
    void paintGL() override; // RenderScene
    void keyPressEvent(QKeyEvent* event) override; // WM_KEYDOWN
    void keyReleaseEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    void drawScene();
    void drawDebugOverlay();
    void updateCamera();
    // zwraca czy przycisk jest wcisniety
    [[nodiscard]] bool isPressed(Qt::Key key) const;

    // modele
    Model tractorModel;
    Model worldModel;

    // ustawienia kamery
    using cf = const float;
    cf fovStep = 2.5f;
    cf minFov = 15.0f;
    cf maxFov = 100.0f;
    cf maxYawPitch = 89.0f;

    // ustawienia myszy
    cf mousePanSpeed = 0.05f; // lewy: przesuw X i Z, jednostki swiata na piksel
    cf mouseHeightSpeed = 0.05f; // srodkowy: przesuw Y, jednostki swiata na piksel
    cf mouseRotSpeed = 0.3f; // prawy: yaw i pitch, stopnie na piksel
    QPoint lastMousePos; // pozycja kursora z poprzedniego zdarzenia, do liczenia dx i dy

    // traktor sterowanie
    // obrot kol
    float wheelRotation = 0.0f;
    float bigWheelRatio = 1.0f;
    float smallWheelRation = bigWheelRatio * 2.0f;
    // pozycja traktora
    float xPos = 0.0f;
    float yPos = 0.0f;
    float zPos = 0.0f;
    // float wheelTurn
    float turnRot = 0.0f; // od -45 do 45

    // obrot modelu
    float xRot = 0.0f;
    float yRot = 0.0f;
    float zRot = 0.0f;

    // kamera
    float cameraX = 5.0f;
    float cameraY = 3.0f;
    float cameraZ = 4.0f;
    float cameraYaw = 52.0f;
    float cameraPitch = -10.0f;
    float fieldOfView = 50.0f;
    double aspectRatio = 1.6;

    // przelaczniki
    bool wireframe = false;
    bool showDebug = false; // F3 pokazuje i ukrywa debug menu

    // wcisniete klawisze
    QSet<int> pressedKeys;
    // tiki
    QTimer gameTimer;
};
