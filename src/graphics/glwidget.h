#pragma once /* zapobiega ponownej definicji (redefinition error) gdy np. glwidget importuje scene.h ktore w srodku ma
include glwidget */

#include <QOpenGLFunctions_1_1>
#include <QOpenGLWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QSet>

#include "Model.h"
#include "Terrain.h"
#include "audio/Sound.h"
#include "physics/Barrels.h"
#include "physics/Collision.h"
#include "race/Finale.h"
#include "race/Race.h"
#include "./graphics/Mesh.h"

class QKeyEvent;
class QWheelEvent;
class QMouseEvent;


/**
 * @brief Glowny widget sceny, rysuje swiat i traktor klasycznym OpenGL 1.1 i obsluguje sterowanie.
 *
 * Dziedziczy po QOpenGLWidget (okno z kontekstem OpenGL) i po QOpenGLFunctions_1_1 (to wstrzykuje funkcje klasycznego
 * OpenGL, takie jak glBegin czy glRotatef). Petla gry ma staly krok 120 razy na sekunde.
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
    void updateTractor();
    void collide(float oldX, float oldZ, float oldYaw);
    void returnToRoad();
    void drawBorderScreen();
    void drawHud();
    void restartRace();
    void updateGround();
    void gameLoop();
    void drawWindmill();
    void drawFrontWheel(const std::vector<std::string>& parts, float pz);
    void drawRearWheels(const std::vector<std::string>& parts);
    void drawSteeringWheel(const std::vector<std::string>& parts);
    [[nodiscard]] bool isPressed(Qt::Key key) const;

    /// to, co sie rusza na ekranie: traktor i kamera
    struct Pose
    {
        float x, y, z, yaw, pitch, roll, wheels, steer;
        float camX, camY, camZ, camYaw, camPitch;
    };
    [[nodiscard]] Pose currentPose() const;
    void setPose(const Pose& pose);
    static Pose mixPose(const Pose& a, const Pose& b, float t);

    using cf = const float; ///< skrot dla stalych

    // ===== modele =====
    Model tractorModel;
    Model worldModel;
    Terrain terrain; ///< wysokosc ziemi i droga, liczone z modelu swiata
    Sound sound; ///< dzwiek silnika
    Collision walls; ///< sciany i ploty
    Barrels barrels; ///< beczki do przepychania
    Race race; ///< okrazenia, czasy i napisy na ekranie
    Finale finale; ///< puchar i krowy po mecie
    Collision border; ///< niewidzialna granica trasy z oryginalnej mapy

    // ===== petla gry i sterowanie =====
    QTimer gameTimer; ///< budzi petle co 1 ms, o liczbie tikow decyduje zegar
    QElapsedTimer frameClock; ///< mierzy czas od poprzedniego wywolania petli
    qint64 accumulatorNs = 0; ///< czas jeszcze nie przerobiony na tiki
    Pose previousPose{}; ///< stan sprzed ostatniego tiku, do interpolacji
    static constexpr qint64 tickNs = 1'000'000'000 / 120; ///< dlugosc tiku, 120 tikow na sekunde
    static constexpr int maxTicksPerLoop = 12; ///< po przycieciu gry nadrabiamy najwyzej tyle tikow
    static constexpr int ticksPerFrame = 2; ///< rysujemy co drugi tik, czyli 60 klatek na sekunde
    int ticksSinceFrame = 0; ///< tiki od ostatniej zamowionej klatki
    QSet<int> pressedKeys; ///< aktualnie wcisniete klawisze

    // ===== licznik klatek do debug menu =====
    QElapsedTimer fpsClock;
    int frameCount = 0;
    int fps = 0;

    // ===== traktor: pozycja i kierunek =====
    float xPos = 25.0f;
    float yPos = 4.0f;
    float zPos = 212.0f;
    float tractorYaw = 90.0f; ///< kierunek jazdy w stopniach, 0 oznacza jazde wzdluz -Z jak kamera
    cf modelYawOffset = 90.0f; ///< obrot modelu, zeby jego przod zgadzal sie z kierunkiem jazdy

    // ===== traktor: predkosc =====
    float currentSpeed = 0.0f; ///< v, aktualna predkosc w jednostkach na tik
    float driveSpeed = 0.00255f; ///< przyspieszenie od W i S na tik
    float friction = 0.0067f; ///< wspolczynnik tarcia µ na drodze
    float frictionGrass = 0.02f; ///< tarcie poza droga, wieksze, wiec traktor jest tam wolniejszy
    float maxSpeed = 3.0f;
    cf turnFriction = 0.0023f; ///< dodatkowe tarcie przy pelnym skrecie, wiecej = mocniej hamuje w zakrecie

    // ===== traktor: ulozenie na ziemi =====
    bool onRoad = false; ///< czy tylna os jest na drodze
    float tractorPitch = 0.0f; ///< pochylenie przod/tyl w stopniach, dodatnie to przod w gorze
    float tractorRoll = 0.0f; ///< przechyl na bok w stopniach, dodatni to prawa strona nizej
    cf wheelBottom = 0.124f; ///< Y spodu kol w modelu, ten punkt ma dotykac ziemi
    cf halfTrack = 0.95f; ///< polowa rozstawu kol, do liczenia przechylu

    // ===== traktor: poslizg =====
    float velX = 0.0f; ///< prawdziwa predkosc po X, przy poslizgu spoznia sie za kierunkiem traktora
    float velZ = 0.0f; ///< prawdziwa predkosc po Z
    cf slideStartSpeed = 0.155f; ///< od tej predkosci zaczyna sie poslizg
    cf slideFullSpeed = 0.21f; ///< od tej predkosci poslizg jest pelny
    cf gripNormal = 0.15f; ///< przyczepnosc ponizej progu, praktycznie bez poslizgu
    cf gripSlide = 0.015f; ///< przyczepnosc przy maksymalnej predkosci, im mniej tym slizej
    cf slideUndersteer = 0.5f; ///< o ile slabiej traktor skreca przy pelnym poslizgu, 0.5 = o polowe

    // ===== traktor: kolizje, dwa okregi nad osiami =====
    cf rearBodyRadius = 1.3f;
    cf frontBodyRadius = 1.0f;

    // ===== granica trasy i powrot na droge =====
    bool bordersOn = true; ///< pozniej przelacznik w menu
    int returnTick = 0; ///< 0 to normalna jazda, wieksze liczy tiki od uderzenia w granice
    static constexpr int blackTicks = 150; ///< czarny ekran z napisem, 1.25 s
    static constexpr int fadeTicks = 60; ///< rozjasnianie, 0.5 s
    static constexpr int returnTicks = 600; ///< dojazd z powrotem na droge, 5 s
    int roadTicks = 0; ///< co sekunde jazdy po drodze zapamietujemy miejsce
    float safeX = 25.0f; ///< miejsce na drodze, do ktorego wracamy
    float safeZ = 212.0f;
    float safeYaw = 90.0f;
    float lastRoadX = 25.0f; ///< nowsze miejsce, stanie sie bezpiecznym po sekundzie
    float lastRoadZ = 212.0f;
    float lastRoadYaw = 90.0f;
    float crashX = 0.0f; ///< miejsce uderzenia w granice
    float crashZ = 0.0f;
    float crashYaw = 0.0f;

    // ===== traktor: skret =====
    float wheelTurnRot = 0.0f; ///< delta, kat skretu kol w stopniach, od -35 do 35
    cf wheelBase = 3.63f; ///< rozstaw osi = L
    cf maxSteerAngle = 35.0f; ///< maksymalny skret w stopniach, na postoju
    cf maxSteerAtTopSpeed = 18.0f; ///< maksymalny skret przy pelnej predkosci
    cf steerSpeed = 0.75f; ///< o ile stopni na tik skrecaja kola
    cf steerReturn = 1.0f; ///< o ile stopni na tik wracaja na wprost

    // ===== traktor: geometria modelu (wartosci odczytane z c330.obj) =====
    cf rearAxleX = -2.556f; ///< X tylnej osi w modelu, wokol niej skreca traktor
    cf frontWheelX = 1.07f; ///< X srodka przednich kol
    cf frontWheelY = 0.635f; ///< Y srodka przednich kol
    cf frontWheelZ = 0.81f; ///< odleglosc przednich kol od osi traktora, lewe ma minus, prawe plus
    cf frontWheelRadius = 0.51f; // promień przedni
    cf rearWheelRadius = 0.95f; // promień tylni
    cf rearWheelY = 1.074f; ///< Y srodka tylnych kol

    // ===== traktor: kierownica (srodek i os kolumny odczytane z c330.obj) =====
    cf steeringWheelX = -1.245f;
    cf steeringWheelY = 2.211f;
    cf steeringAxisX = -0.564f; ///< os jest pochylona do tylu
    cf steeringAxisY = 0.826f;
    cf steeringRatio = 3.0f; ///< ile stopni kierownicy na stopien skretu kol

    // ===== traktor: toczenie kol =====
    float wheelRotation = 0.0f;
    float bigWheelRatio = 1.0f;
    float smallWheelRatio = bigWheelRatio * 2.0f;

    // ===== wiatrak (srodek i os smigla odczytane z farm.obj) =====
    float windmillAngle = 0.0f;
    cf windmillSpeed = 0.33f; ///< stopnie na tik, czyli okolo 40 stopni na sekunde
    cf windmillX = 217.916f;
    cf windmillY = 34.361f;
    cf windmillZ = -31.619f;
    cf windmillAxisX = -0.637f; ///< os jest pozioma, skierowana skosnie
    cf windmillAxisZ = 0.771f;

    // ===== obrot modelu sceny =====
    float xRot = 0.0f;
    float yRot = 0.0f;
    float zRot = 0.0f;

    // ===== kamera: stan =====
    float cameraX = 15.0f;
    float cameraY = 5.0f;
    float cameraZ = 210.0f;
    float cameraYaw = 82.0f;
    float cameraPitch = -10.0f;
    float fieldOfView = 50.0f;
    double aspectRatio = 1.6;
    bool noclip = false; ///< F2: true to wolna kamera z myszki

    // ===== kamera: ustawienia =====
    cf fovStep = 2.5f;
    cf minFov = 15.0f;
    cf maxFov = 100.0f;
    cf maxYawPitch = 89.0f;

    /// ustawienie kamery za traktorem: odleglosc, wysokosc i pochylenie w dol
    struct CamPreset
    {
        float distance;
        float height;
        float pitch;
    };

    /// presety pod C i V, od widoku na wprost do prawie z gory
    static constexpr CamPreset camPresets[] = {
        {9.0f, 2.8f, -3.0f},
        {10.0f, 4.0f, -5.0f},
        {11.0f, 7.0f, -18.0f},
        {9.0f, 12.0f, -40.0f},
        {3.0f, 16.0f, -72.0f},
    };
    static constexpr int camPresetCount = sizeof(camPresets) / sizeof(camPresets[0]);
    int camPreset = 1; ///< numer wybranego presetu

    // widok z oczu Moorhuhna (B), punkt w jego glowie we wspolrzednych modelu
    // glowa jej nie zaslania, bo jest blizej niz bliska plaszczyzna obcinania (1.0)
    bool fpvView = false;
    cf fpvModelX = -2.25f; ///< przod modelu to +X
    cf fpvModelY = 2.9f;  ///< wysokosc nad ziemia
    cf fpvPitch = -8.0f;  ///< lekko w dol, zeby bylo widac maske
    cf camFollow = 0.041f;    ///< jaka czesc roznicy katow kamera nadrabia w jednym tiku, 1 to sztywno

    // ===== mysz =====
    cf mousePanSpeed = 0.05f; ///< lewy: przesuw X i Z, jednostki swiata na piksel
    cf mouseHeightSpeed = 0.05f; ///< srodkowy: przesuw Y, jednostki swiata na piksel
    cf mouseRotSpeed = 0.3f; ///< prawy: yaw i pitch, stopnie na piksel
    QPoint lastMousePos; ///< pozycja kursora z poprzedniego zdarzenia, do liczenia dx i dy

    // ===== przelaczniki =====
    bool wireframe = false;
    bool showDebug = false; ///< F3 pokazuje i ukrywa debug menu
};
