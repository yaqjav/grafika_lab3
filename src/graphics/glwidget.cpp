#include "glwidget.h"

#include <windows.h>
#include <GL/glu.h>

#include <QMessageBox>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QKeyEvent>
#include <algorithm>


/**
 * @brief Konstruktor sceny, wlacza fokus klawiatury i odpala petle gry.
 *
 * Timer co 1 ms budzi gameLoop, ktora liczy ruch w stalym rytmie 120 razy na sekunde. Precyzyjny typ timera jest
 * potrzebny, bo domyslny moze sie spozniac.
 *
 * @param parent okno rodzic, nullptr gdy widget jest samodzielny
 *
 * @example
 * auto* scene = new GLWidget(this);
 */
GLWidget::GLWidget(QWidget* parent) : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    connect(&gameTimer, &QTimer::timeout, this, [this]() { gameLoop(); });
    gameTimer.setTimerType(Qt::PreciseTimer);
    frameClock.start();
    fpsClock.start();
    gameTimer.start(1);
    sound.start();
}

/**
 * @brief Petla gry ze stalym krokiem czasu.
 *
 * Czas, ktory uplynal od poprzedniego wywolania, zbiera sie w akumulatorze. Za kazde pelne 1/120 sekundy wykonujemy
 * jeden tik ruchu, wiec predkosc gry nie zalezy od tego, jak czesto timer faktycznie zadziala ani ile klatek na
 * sekunde pokazuje monitor. Po dluzszym przycieciu nadmiar czasu odrzucamy, zeby traktor nie przeskoczyl.
 */
void GLWidget::gameLoop()
{
    accumulatorNs += frameClock.nsecsElapsed();
    frameClock.restart();
    accumulatorNs = std::min(accumulatorNs, tickNs * maxTicksPerLoop);

    bool moved = false;
    while (accumulatorNs >= tickNs)
    {
        previousPose = currentPose();
        updateTractor();
        race.tick(isPressed(Qt::Key_W));
        if (returnTick == 0) race.check(previousPose.x, xPos, zPos);
        const bool stopped = race.isFinished() && returnTick == 0 && std::abs(currentSpeed) < 0.01f;
        finale.tick(stopped, xPos, yPos + wheelBottom, zPos, tractorYaw, terrain);
        if (finale.justRisen()) sound.playCheer();
        updateCamera(); // po ruchu traktora, zeby kamera nie spozniala sie o tik
        windmillAngle = std::fmod(windmillAngle + windmillSpeed, 360.0f);
        accumulatorNs -= tickNs;
        moved = true;
        ticksSinceFrame++;
    }
    if (moved)
    {
        const float topSpeed = driveSpeed * (1.0f - friction) / friction;
        sound.setEngine(std::abs(currentSpeed) / topSpeed);
    }
    if (ticksSinceFrame >= ticksPerFrame)
    {
        ticksSinceFrame %= ticksPerFrame;
        update();
    }
}

/**
 * @brief Jednorazowa konfiguracja OpenGL, czyli odpowiednik SetupRC z gl_template.c.
 *
 * Wlacza test glebokosci, swiatlo, materialy i wczytuje modele z dysku. Robimy to tutaj, a nie w konstruktorze, bo
 * dopiero w tym miejscu Qt ma gotowy kontekst OpenGL.
 */
void GLWidget::initializeGL()
{
    initializeOpenGLFunctions();
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);

    glEnable(GL_TEXTURE_2D);

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    const GLfloat ambient[] = {0.3f, 0.3f, 0.3f, 1.0f};
    const GLfloat diffuse[] = {0.7f, 0.7f, 0.7f, 1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);

    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_COLOR_MATERIAL);

    glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
    glShadeModel(GL_FLAT);
    glEnable(GL_NORMALIZE);

    const auto pathTractor = std::string("../assets/c330.obj");
    if (const bool success = tractorModel.loadModel(pathTractor); !success)
        QMessageBox::critical(this, "Error", "Nie udalo sie odczytac pliku traktora.");
    const auto pathWorld = std::string("../assets/farm/farm.obj");
    if (const bool success = worldModel.loadModel(pathWorld); !success)
        QMessageBox::critical(this, "Error", "Nie udalo sie odczytac pliku swiata.");
    terrain.build(worldModel.getMeshes());
    walls.build(worldModel.getMeshes(), terrain);
    Model borderModel; // potrzebny tylko do zbudowania odcinkow, nie rysujemy go
    if (!borderModel.loadModel("../assets/border.obj"))
        QMessageBox::critical(this, "Error", "Nie udalo sie odczytac pliku granicy.");
    border.build(borderModel.getMeshes(), terrain, true);
    barrels.build(worldModel.takeMeshes("farm_Tex_0017_0"), terrain); // beczki rysujemy osobno
    if (!finale.load())
        QMessageBox::critical(this, "Error", "Nie udalo sie odczytac pucharu albo krowy.");
    updateGround();
    previousPose = currentPose();
}

/**
 * @brief Reaguje na zmiane rozmiaru okna, odpowiednik ChangeSize z gl_template.c.
 *
 * Liczy proporcje obrazu (aspectRatio), zeby scena sie nie rozciagala, i ustawia okno rysowania na caly widget.
 *
 * @param w nowa szerokosc w pikselach
 * @param h nowa wysokosc w pikselach, 0 zamieniamy na 1 zeby nie dzielic przez zero
 */
void GLWidget::resizeGL(int w, int h)
{
    if (h == 0)
        h = 1;

    aspectRatio = static_cast<double>(w) / static_cast<double>(h);
    glViewport(0, 0, w, h);
}

/**
 * @brief Rysuje jedna klatke, odpowiednik RenderScene z gl_template.c.
 *
 * Kolejnosc ma znaczenie: najpierw projekcja (perspektywa z FOV), potem kamera (obrot i przesuniecie), na koncu swiat i
 * nakladka debug. Kamera to w OpenGL przesuniecie calego swiata w druga strone, dlatego wartosci sa z minusem.
 */
void GLWidget::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // rysujemy stan miedzy dwoma ostatnimi tikami, t mowi ile czasu minelo od ostatniego
    const float t = std::min(static_cast<float>(accumulatorNs + frameClock.nsecsElapsed()) / tickNs, 1.0f);
    const Pose now = currentPose();
    setPose(mixPose(previousPose, now, t));

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(fieldOfView, aspectRatio, 1.0, 2000.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glRotatef(-cameraPitch, 1.0f, 0.0f, 0.0f);
    glRotatef(-cameraYaw, 0.0f, 1.0f, 0.0f);
    glTranslatef(-cameraX, -cameraY, -cameraZ);
    glTranslatef(finale.shake(0.9f), finale.shake(1.3f), 0.0f); // trzesienie mapy, gdy wyjezdza puchar

    constexpr GLfloat lightDirection[] = {1.0f, 1.0f, 2.0f, 0.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, lightDirection);

    glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

    glPushMatrix();

    glRotatef(xRot, 1.0f, 0.0f, 0.0f);
    glRotatef(yRot, 0.0f, 1.0f, 0.0f);
    glRotatef(zRot, 0.0f, 0.0f, 1.0f);

    drawScene();

    glPopMatrix();

    // licznik klatek, wynik odswiezany raz na sekunde
    ++frameCount;
    if (fpsClock.elapsed() >= 1000)
    {
        fps = static_cast<int>(frameCount * 1000 / fpsClock.restart());
        frameCount = 0;
    }

    drawHud();
    drawBorderScreen();
    drawDebugOverlay();

    setPose(now); // fizyka dalej liczy od prawdziwego stanu
}

/**
 * @brief Zbiera pozycje traktora i kamery w jedna strukture.
 */
GLWidget::Pose GLWidget::currentPose() const
{
    return {
        xPos, yPos, zPos, tractorYaw, tractorPitch, tractorRoll, wheelRotation, wheelTurnRot,
        cameraX, cameraY, cameraZ, cameraYaw, cameraPitch
    };
}

/**
 * @brief Wpisuje pozycje traktora i kamery ze struktury z powrotem do pol klasy.
 *
 * @param pose stan do ustawienia
 */
void GLWidget::setPose(const Pose& pose)
{
    xPos = pose.x;
    yPos = pose.y;
    zPos = pose.z;
    tractorYaw = pose.yaw;
    tractorPitch = pose.pitch;
    tractorRoll = pose.roll;
    wheelRotation = pose.wheels;
    wheelTurnRot = pose.steer;
    cameraX = pose.camX;
    cameraY = pose.camY;
    cameraZ = pose.camZ;
    cameraYaw = pose.camYaw;
    cameraPitch = pose.camPitch;
}

/**
 * @brief Interpolacja liniowa miedzy dwoma stanami: a + (b - a) * t.
 *
 * Gra liczy ruch 120 razy na sekunde, a monitor rysuje we wlasnym rytmie. Zamiast pokazywac ostatni tik, pokazujemy
 * punkt miedzy dwoma ostatnimi, wiec ruch jest rowny przy kazdym odswiezaniu. Katy yaw liczymy krotsza droga.
 *
 * @param a stan sprzed ostatniego tiku
 * @param b stan po ostatnim tiku
 * @param t od 0 (stan a) do 1 (stan b)
 * @return stan posredni
 */
GLWidget::Pose GLWidget::mixPose(const Pose& a, const Pose& b, const float t)
{
    const auto lerp = [t](float from, float to) { return from + (to - from) * t; };
    const auto angle = [t](float from, float to) { return from + std::remainder(to - from, 360.0f) * t; };
    return {
        lerp(a.x, b.x), lerp(a.y, b.y), lerp(a.z, b.z), angle(a.yaw, b.yaw), lerp(a.pitch, b.pitch),
        lerp(a.roll, b.roll), lerp(a.wheels, b.wheels), lerp(a.steer, b.steer),
        lerp(a.camX, b.camX), lerp(a.camY, b.camY), lerp(a.camZ, b.camZ), angle(a.camYaw, b.camYaw),
        lerp(a.camPitch, b.camPitch)
    };
}

/**
 * @brief Rysuje napisy wyscigu na wierzchu sceny.
 */
void GLWidget::drawHud()
{
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_ALPHA_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    QPainter painter(this);
    race.draw(painter, rect());
    finale.drawText(painter, rect(), race);
    painter.end();

    glEnable(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

/**
 * @brief Zaczyna wyscig od nowa (klawisz R): traktor wraca na start, beczki na swoje miejsca, czas sie zeruje.
 */
void GLWidget::restartRace()
{
    race.reset();
    finale.reset();
    sound.stopCheer();
    barrels.reset();
    xPos = safeX = lastRoadX = 25.0f;
    zPos = safeZ = lastRoadZ = 212.0f;
    tractorYaw = safeYaw = lastRoadYaw = cameraYaw = 90.0f;
    currentSpeed = velX = velZ = wheelTurnRot = 0.0f;
    returnTick = 0;
    roadTicks = 0;
    updateGround();
    updateCamera();
    previousPose = currentPose(); // bez plynnego przejazdu kamery przez pol mapy
}

/**
 * @brief Po uderzeniu w granice zaslania scene czarnym ekranem z napisem, a potem go rozjasnia.
 *
 * QPainter rysuje na wierzchu sceny, wiec na ten czas wylaczamy swiatlo, test glebokosci i test alfy. Bez
 * wylaczenia testu alfy rozjasnianie urwaloby sie w polowie.
 */
void GLWidget::drawBorderScreen()
{
    if (returnTick == 0 || returnTick >= blackTicks + fadeTicks) return;

    const int alpha = 255 * std::min(blackTicks + fadeTicks - returnTick, fadeTicks) / fadeTicks;

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_ALPHA_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    QPainter painter(this);
    painter.fillRect(rect(), QColor(0, 0, 0, alpha));
    painter.setPen(QColor(255, 255, 255, alpha));
    painter.setFont(QFont("Arial", 32, QFont::Bold));
    painter.drawText(rect(), Qt::AlignCenter, "Nie t\u0119dy droga!");
    painter.end();

    glEnable(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

/**
 * @brief Rysuje obiekty sceny, czyli swiat i traktor.
 *
 * Wydzielone z paintGL, zeby paintGL zajmowal sie tylko kamera i projekcja, a tu byla sama zawartosc swiata.
 * Traktor jest przesuniety tak, zeby punkt (xPos, zPos) byl srodkiem tylnej osi. Kadlub rysujemy bez kol, a kola
 * osobno, zeby mogly sie toczyc, a przednie dodatkowo skrecac.
 */
void GLWidget::drawScene()
{
    // przestrzeń
    // niebo rysujemy bez swiatla, zeby scianki kopuly nie mialy roznej jasnosci
    worldModel.drawParts({"sky", "wiatrak"}, false); // wszystko poza niebem i smiglem
    glDisable(GL_LIGHTING);
    worldModel.drawParts({"sky"}, true);  // samo niebo
    glEnable(GL_LIGHTING);
    drawWindmill();
    barrels.draw(terrain);
    finale.draw();

    glPushMatrix();
    // traktorek
    glTranslatef(xPos, yPos + wheelBottom, zPos); // punkt styku tylnych kol z ziemia
    glRotatef(tractorYaw + modelYawOffset, 0, 1, 0);
    glRotatef(tractorPitch, 0, 0, 1); // przod modelu to +X
    glRotatef(tractorRoll, 1, 0, 0);
    glTranslatef(-rearAxleX, -wheelBottom, 0.0f); // tylna os trafia w (xPos, zPos)
    const std::vector<std::string> leftWheel = {
        "Piasta",
        "Alus",
        "Felga",
        "Opona"
    };
    const std::vector<std::string> rightWheel = {
        "Piasta.001",
        "Alus.001",
        "Felga.001",
        "Opona.001"
    };
    const std::vector<std::string> rearWheels = {
        "Alus.002",
        "Felga.002",
        "Opona.002",
        "Alus.003",
        "Felga.003",
        "Opona.003"
    };
    const std::vector<std::string> steeringWheel = {
        "Obrecz",
        "Cube.011",
        "Cube.012",
        "Słupek.001"
    };
    std::vector<std::string> separatedParts = leftWheel;
    separatedParts.insert(separatedParts.end(), rightWheel.begin(), rightWheel.end());
    separatedParts.insert(separatedParts.end(), rearWheels.begin(), rearWheels.end());
    separatedParts.insert(separatedParts.end(), steeringWheel.begin(), steeringWheel.end());
    tractorModel.drawParts(separatedParts, false); // traktor
    drawFrontWheel(leftWheel, -frontWheelZ);
    drawFrontWheel(rightWheel, frontWheelZ);
    drawRearWheels(rearWheels);
    drawSteeringWheel(steeringWheel);
    glPopMatrix();
}

/**
 * @brief Rysuje kierownice obrocona zgodnie ze skretem przednich kol.
 *
 * Kierownica jest pochylona, wiec obracamy ja nie wokol osi Y, tylko wokol osi kolumny. Przesuwamy srodek kierownicy
 * do poczatku ukladu, obracamy i przesuwamy z powrotem, tak samo jak przy kolach.
 *
 * @param parts nazwy meshy, ktore tworza obrecz i ramiona
 */
void GLWidget::drawSteeringWheel(const std::vector<std::string>& parts)
{
    glPushMatrix();
    glTranslatef(steeringWheelX, steeringWheelY, 0.0f);
    glRotatef(-wheelTurnRot * steeringRatio, steeringAxisX, steeringAxisY, 0.0f);
    glTranslatef(-steeringWheelX, -steeringWheelY, 0.0f);
    tractorModel.drawParts(parts, true);
    glPopMatrix();
}

/**
 * @brief Rysuje smiglo wiatraka obrocone o aktualny kat.
 *
 * Smiglo to w farm.obj osobny obiekt "wiatrak". Jego srodek przesuwamy do poczatku ukladu, obracamy wokol osi walu i
 * przesuwamy z powrotem. Kat rosnie w petli gry, wiec smiglo kreci sie caly czas ze stala predkoscia.
 */
void GLWidget::drawWindmill()
{
    glPushMatrix();
    glTranslatef(windmillX, windmillY, windmillZ);
    glRotatef(windmillAngle, windmillAxisX, 0.0f, windmillAxisZ);
    glTranslatef(-windmillX, -windmillY, -windmillZ);
    worldModel.drawParts({"wiatrak"}, true);
    glPopMatrix();
}

/**
 * @brief Rysuje tekstowa nakladke debug (pozycja kamery, FOV, siatka), pokazywana pod F3.
 *
 * Inspirowane Minecraftem. Tekst rysuje QPainter, a ten potrzebuje wylaczonego swiatla i testu glebokosci, wiec
 * wylaczamy je na czas rysowania i przywracamy na koncu. Gdy showDebug jest false, nie ruszamy stanu OpenGL w ogole.
 *
 */
void GLWidget::drawDebugOverlay()
{
    if (!showDebug) return; // F3 wylaczone, nic nie rysujemy

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    QPainter painter(this);
    painter.setPen(Qt::black);
    painter.setFont(QFont("Consolas", 10));

    const QString text = QString(
                             "Model Rot:  X=%1  Y=%2  Z=%3\n"
                             "Camera Pos: X=%4  Y=%5  Z=%6\n"
                             "Camera Rot: Yaw=%7  Pitch=%8\n"
                             "FOV: %9 | Aspect: %10 | Wireframe: %11\n"
                             "Model Pos: X=%12 Y=%13 Z=%14 | turnRot=%15 | speed=%16\n"
                             "FPS: %17 | podloze: %18"
                         )
                         .arg(xRot, 0, 'f', 1)
                         .arg(yRot, 0, 'f', 1)
                         .arg(zRot, 0, 'f', 1)
                         .arg(cameraX, 0, 'f', 1)
                         .arg(cameraY, 0, 'f', 1)
                         .arg(cameraZ, 0, 'f', 1)
                         .arg(cameraYaw, 0, 'f', 1)
                         .arg(cameraPitch, 0, 'f', 1)
                         .arg(fieldOfView, 0, 'f', 1)
                         .arg(aspectRatio, 0, 'f', 2)
                         .arg(wireframe ? "ON" : "OFF")
                         .arg(xPos, 0, 'f', 1)
                         .arg(yPos, 0, 'f', 1)
                         .arg(zPos, 0, 'f', 1)
                         .arg(wheelTurnRot, 0, 'f', 1)
                         .arg(currentSpeed, 0, 'f', 3)
                         .arg(fps)
                         .arg(onRoad ? "droga" : "trawa");


    painter.drawText(rect().adjusted(12, 12, -12, -12), Qt::AlignLeft | Qt::AlignTop, text);
    painter.end();

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

/**
 * @brief Obsluguje klawisze, ktore dzialaja jednorazowo (G, F3, Home), i zapisuje wcisniety klawisz w zbiorze.
 *
 * Akcje typu przelacznik (siatka, debug) musza zadzialac raz na wcisniecie, wiec ignorujemy autopowtarzanie klawisza.
 * Klawisze ruchu czytamy osobno, co klatke, ze zbioru pressedKeys (patrz updateCamera).
 *
 * @param event zdarzenie klawiatury, z niego bierzemy kod klawisza
 */
void GLWidget::keyPressEvent(QKeyEvent* event)
{
    if (finale.keyPress(event, race))
    {
        pressedKeys.clear();
        return;
    }
    pressedKeys.insert(event->key());

    switch (event->key())
    {
    // siatka, bez autopowtarzania, zeby nie migala
    case Qt::Key_G:
        if (!event->isAutoRepeat()) wireframe = !wireframe;
        break;

    // debug menu (jak w Minecrafcie), bez autopowtarzania, zeby nie migalo
    case Qt::Key_F3:
        if (!event->isAutoRepeat()) showDebug = !showDebug;
        break;

    case Qt::Key_F2:
        if (!event->isAutoRepeat()) noclip = !noclip;
        break;

    // widok kamery: C nizej, V wyzej, B z oczu Moorhuhna
    case Qt::Key_C:
        if (!event->isAutoRepeat())
        {
            camPreset = std::max(camPreset - 1, 0);
            fpvView = false;
        }
        break;

    case Qt::Key_V:
        if (!event->isAutoRepeat())
        {
            camPreset = std::min(camPreset + 1, camPresetCount - 1);
            fpvView = false;
        }
        break;

    case Qt::Key_B:
        if (!event->isAutoRepeat()) fpvView = !fpvView;
        break;

    case Qt::Key_R:
        if (!event->isAutoRepeat()) restartRace();
        break;

    // reset
    case Qt::Key_Home:
        xRot = 0.0f;
        yRot = 0.0f;
        zRot = 0.0f;
        fieldOfView = 50.0f;
        wireframe = false;
        noclip = false;
        fpvView = false;
        camPreset = 1;
        cameraYaw = tractorYaw; // od razu za traktorem, bez dojezdzania
        updateCamera();
        break;

    default:
        QOpenGLWidget::keyPressEvent(event);
        return;
    }
}

/**
 * @brief Usuwa klawisz ze zbioru wcisnietych, gdy gracz naprawde go puscil.
 *
 * Autopowtarzanie systemu wysyla pary "puscil i wcisnal", wiec je pomijamy. Inaczej zbior chwilowo bylby pusty i ruch by
 * szarpal.
 *
 * @param event zdarzenie klawiatury, z niego bierzemy kod klawisza
 */
void GLWidget::keyReleaseEvent(QKeyEvent* event)
{
    if (event->isAutoRepeat()) return;
    pressedKeys.remove(event->key());
    QOpenGLWidget::keyReleaseEvent(event);
}

/**
 * @brief Zmienia kat widzenia (FOV) kolkiem myszy, czyli zoom.
 *
 * Jeden zabek kolka to 120 jednostek, wiec dzielimy przez 120 i dostajemy stale +-1 na zabek. Touchpad daje mniejsze
 * wartosci, wiec zoom jest wtedy plynny. Mniejszy FOV przybliza obraz.
 *
 * @param event zdarzenie kolka, z niego bierzemy angleDelta
 */
void GLWidget::wheelEvent(QWheelEvent* event)
{
    const float delta = event->angleDelta().y() / 120.0f;

    fieldOfView = std::clamp(fieldOfView - delta * fovStep, minFov, maxFov);

    event->accept();
    QOpenGLWidget::wheelEvent(event);
}

/**
 * @brief Zapamietuje, gdzie byl kursor w chwili wcisniecia przycisku myszy.
 *
 * Bez tego pierwszy ruch po wcisnieciu liczylby roznice wzgledem starej pozycji i kamera by "skoczyla".
 *
 * @param event zdarzenie myszy, z niego bierzemy pozycje kursora
 */
void GLWidget::mousePressEvent(QMouseEvent* event)
{
    lastMousePos = event->pos();
    QOpenGLWidget::mousePressEvent(event);
}

/**
 * @brief Zamienia przesuniecie kursora na ruch kamery, zaleznie od wcisnietego przycisku.
 *
 * Lewy przesuwa kamere po ziemi wzgledem kierunku patrzenia, srodkowy w Y, prawy obraca (yaw i pitch). Przyciski sprawdzamy osobnymi if, tak jak
 * klawisze, bo moga byc wcisniete naraz. Pitch ograniczamy do +-89 stopni, zeby kamera nie przekrecila sie przez glowe.
 *
 * @param event zdarzenie myszy, z niego bierzemy pozycje kursora i wcisniete przyciski
 */
void GLWidget::mouseMoveEvent(QMouseEvent* event)
{
    const auto dx = static_cast<float>(event->pos().x() - lastMousePos.x());
    const auto dy = static_cast<float>(event->pos().y() - lastMousePos.y());

    if (event->buttons() & Qt::LeftButton)
    {
        // prawo kamery to (cos, -sin), a tyl to (sin, cos), wiec dx idzie w bok, a dy przod i tyl
        const float yawRad = static_cast<float>(cameraYaw * M_PI) / 180.0f;
        cameraX -= (std::cos(yawRad) * dx + std::sin(yawRad) * dy) * mousePanSpeed;
        cameraZ -= (-std::sin(yawRad) * dx + std::cos(yawRad) * dy) * mousePanSpeed;
    }
    if (event->buttons() & Qt::MiddleButton)
    {
        cameraY += dy * mouseHeightSpeed;
    }
    if (event->buttons() & Qt::RightButton)
    {
        cameraYaw -= dx * mouseRotSpeed;
        cameraPitch = std::clamp(cameraPitch - dy * mouseRotSpeed, -maxYawPitch, maxYawPitch);
    }

    lastMousePos = event->pos();

    event->accept();
    QOpenGLWidget::mouseMoveEvent(event);
}

/**
 * @brief Ustawia kamere za traktorem, chyba ze wlaczony jest tryb noclip.
 *
 * Kamera stoi w stalej odleglosci za traktorem, ale jej yaw nie przeskakuje od razu na yaw traktora, tylko w kazdym
 * tiku nadrabia czesc roznicy. Dzieki temu na zakrecie widac bok traktora, a swiat nie obraca sie tak gwaltownie.
 * Trzymane klawisze I, J, K, L przestawiaja kamere na przod, lewy bok, tyl i prawy bok, a dwa naraz daja widok po
 * skosie. Po puszczeniu kamera wraca za traktor. Odleglosc i wysokosc bierzemy z presetu wybranego klawiszami C i V.
 * W widoku FPV (B) kamera siedzi w glowie Moorhuhna i obraca sie sztywno razem z traktorem.
 * W trybie noclip (F2) funkcja nic nie robi, wiec kamera steruje sama mysz.
 */
void GLWidget::updateCamera()
{
    if (noclip) return;

    const bool ending = finale.isActive(); // po mecie kamera patrzy z gory na puchar

    if (fpvView && !ending)
    {
        const float rad = static_cast<float>(tractorYaw * M_PI) / 180.0f;
        const float ahead = fpvModelX - rearAxleX; // ile przed tylna osia
        cameraX = xPos - std::sin(rad) * ahead;
        cameraZ = zPos - std::cos(rad) * ahead;
        cameraY = yPos + fpvModelY;
        cameraYaw = tractorYaw;
        cameraPitch = fpvPitch + tractorPitch;
        return;
    }

    // strona, z ktorej patrzymy: side -1 lewo, +1 prawo; back -1 przod, +1 tyl
    float side = 0.0f;
    float back = 0.0f;
    if (isPressed(Qt::Key_J)) side -= 1.0f;
    if (isPressed(Qt::Key_L)) side += 1.0f;
    if (isPressed(Qt::Key_I)) back -= 1.0f;
    if (isPressed(Qt::Key_K)) back += 1.0f;
    // atan2 zamienia to na kat, bez klawiszy wychodzi 0, czyli widok zza traktora
    const float viewOffset = static_cast<float>(std::atan2(side, back) * 180.0 / M_PI);

    // remainder daje roznice od -180 do 180, wiec kamera obraca sie krotsza droga
    cameraYaw += std::remainder(tractorYaw + viewOffset - cameraYaw, 360.0f) * camFollow;

    const float yawRad = static_cast<float>(cameraYaw * M_PI) / 180.0f;
    const CamPreset preset = ending ? CamPreset{14.0f, 9.0f, -10.0f} : camPresets[camPreset];
    cameraX = xPos + std::sin(yawRad) * preset.distance;
    cameraZ = zPos + std::cos(yawRad) * preset.distance;
    cameraY = yPos + preset.height;
    cameraPitch = preset.pitch;
}

/**
 * @brief Jeden tik jazdy traktora, przod i tyl po kierunku tractorYaw.
 *
 * Traktor ma jechac tam, gdzie "patrzy", wiec ruch rozkladamy na osie X i Z sinusem i cosinusem kata tractorYaw. Gdyby
 * ruszac po samej osi Z, traktor jechalby bokiem, gdy sie obroci.
 *
 */
void GLWidget::updateTractor()
{
    if (returnTick > 0)
    {
        returnToRoad();
        return;
    }

    const float oldX = xPos;
    const float oldZ = zPos;
    const float oldYaw = tractorYaw;

    if (race.isFinished())
    {
        currentSpeed *= 0.97f; // po mecie traktor sam sie zatrzymuje
    }
    else
    {
        if (isPressed(Qt::Key_W)) currentSpeed += driveSpeed;
        if (isPressed(Qt::Key_S)) currentSpeed -= driveSpeed;
    }

    currentSpeed *= 1.0f - (onRoad ? friction : frictionGrass);

    // im szybciej, tym mniejszy dozwolony skret: liniowo od maxSteerAngle do maxSteerAtTopSpeed
    const float topSpeed = driveSpeed * (1.0f - friction) / friction;
    const float speedRatio = std::clamp(std::abs(currentSpeed) / topSpeed, 0.0f, 1.0f);
    const float steerLimit = maxSteerAngle + (maxSteerAtTopSpeed - maxSteerAngle) * speedRatio;

    if (isPressed(Qt::Key_A) || isPressed(Qt::Key_D))
    {
        if (isPressed(Qt::Key_A))
        {
            wheelTurnRot = std::max(wheelTurnRot - steerSpeed, -steerLimit);
        }
        if (isPressed(Qt::Key_D))
        {
            wheelTurnRot = std::min(wheelTurnRot + steerSpeed, steerLimit);
        }
    }
    else
    {
        if (std::abs(wheelTurnRot) <= steerReturn) wheelTurnRot = 0.0f;
        else wheelTurnRot += wheelTurnRot > 0 ? -steerReturn : steerReturn;
    }

    // gdy kola sa juz skrecone, a predkosc rosnie, przycinamy je do nowego limitu
    wheelTurnRot = std::clamp(wheelTurnRot, -steerLimit, steerLimit);

    // skrecone kola hamuja, tym mocniej im wiekszy skret
    currentSpeed *= 1.0f - turnFriction * std::abs(wheelTurnRot) / maxSteerAngle;

    // poslizg rosnie proporcjonalnie: 0 na progu, 1 od predkosci slideFullSpeed
    const float slide = std::clamp(
        (std::abs(currentSpeed) - slideStartSpeed) / (slideFullSpeed - slideStartSpeed), 0.0f, 1.0f
    );

    const float deltaRad = static_cast<float>(wheelTurnRot * M_PI) / 180.0f;
    const float dThetaRad = currentSpeed * std::tan(deltaRad) / wheelBase
        * (1.0f - slideUndersteer * slide); // w poslizgu przod traci przyczepnosc i traktor wyjezdza na zewnatrz
    tractorYaw -= static_cast<float>(dThetaRad * 180.0f / M_PI);

    const float yawRad = static_cast<float>(tractorYaw * M_PI) / 180.0f;
    const float grip = gripNormal + (gripSlide - gripNormal) * slide;

    // prawdziwa predkosc tylko czesciowo dogania te, ktora wynika z kierunku traktora
    velX += (-std::sin(yawRad) * currentSpeed - velX) * grip;
    velZ += (-std::cos(yawRad) * currentSpeed - velZ) * grip;
    xPos += velX;
    zPos += velZ;
    collide(oldX, oldZ, oldYaw);

    wheelRotation += static_cast<float>(currentSpeed / frontWheelRadius * 180.0f / M_PI);

    updateGround();

    if (onRoad && returnTick == 0 && ++roadTicks >= 120)
    {
        roadTicks = 0;
        safeX = lastRoadX;
        safeZ = lastRoadZ;
        safeYaw = lastRoadYaw;
        lastRoadX = xPos;
        lastRoadZ = zPos;
        lastRoadYaw = tractorYaw;
    }
}

/**
 * @brief Jeden tik powrotu na droge po uderzeniu w granice.
 *
 * Najpierw traktor stoi pod czarnym ekranem i podczas rozjasniania, potem plynnie przesuwa sie od miejsca uderzenia
 * do zapamietanego miejsca na drodze. Funkcja t*t*(3-2t) daje lagodny start i koniec. Sterowanie wtedy nie dziala.
 */
void GLWidget::returnToRoad()
{
    returnTick++;
    const int drive = returnTick - blackTicks - fadeTicks;
    if (drive > 0)
    {
        const float t = std::min(static_cast<float>(drive) / returnTicks, 1.0f);
        const float s = t * t * (3.0f - 2.0f * t);
        xPos = crashX + (safeX - crashX) * s;
        zPos = crashZ + (safeZ - crashZ) * s;
        tractorYaw = crashYaw + std::remainder(safeYaw - crashYaw, 360.0f) * s;
    }
    if (drive >= returnTicks)
    {
        returnTick = 0;
        lastRoadX = safeX;
        lastRoadZ = safeZ;
        lastRoadYaw = safeYaw;
    }
    barrels.update(walls);
    updateGround();
}

/**
 * @brief Sprawdza po ruchu, czy traktor w cos uderzyl.
 *
 * Traktor przyblizamy dwoma okregami, nad tylna i nad przednia osia. Sciana lub plot cofaja caly ruch i zeruja
 * predkosc. Granica trasy robi to samo i dodatkowo zaczyna powrot na droge. Beczka zabiera czesc pedu i odjezdza.
 *
 * @param oldX pozycja przed ruchem, os X
 * @param oldZ pozycja przed ruchem, os Z
 * @param oldYaw kierunek przed ruchem
 */
void GLWidget::collide(const float oldX, const float oldZ, const float oldYaw)
{
    const float oldRad = static_cast<float>(oldYaw * M_PI) / 180.0f;
    const float yawRad = static_cast<float>(tractorYaw * M_PI) / 180.0f;
    const float oldFrontX = oldX - std::sin(oldRad) * wheelBase;
    const float oldFrontZ = oldZ - std::cos(oldRad) * wheelBase;
    float frontX = xPos - std::sin(yawRad) * wheelBase;
    float frontZ = zPos - std::cos(yawRad) * wheelBase;

    const bool outside = bordersOn
        && (border.hits(oldX, oldZ, xPos, zPos, rearBodyRadius)
            || border.hits(oldFrontX, oldFrontZ, frontX, frontZ, frontBodyRadius));
    if (outside)
    {
        returnTick = 1;
        crashX = oldX;
        crashZ = oldZ;
        crashYaw = oldYaw;
        wheelTurnRot = 0.0f;
    }

    if (outside
        || walls.hits(oldX, oldZ, xPos, zPos, rearBodyRadius)
        || walls.hits(oldFrontX, oldFrontZ, frontX, frontZ, frontBodyRadius))
    {
        xPos = oldX;
        zPos = oldZ;
        tractorYaw = oldYaw;
        currentSpeed = 0.0f;
        velX = 0.0f;
        velZ = 0.0f;
        frontX = oldFrontX;
        frontZ = oldFrontZ;
    }

    const float beforeX = velX;
    const float beforeZ = velZ;
    barrels.hit(xPos, zPos, rearBodyRadius, velX, velZ);
    barrels.hit(frontX, frontZ, frontBodyRadius, velX, velZ);
    // to, co beczka zabrala prawdziwej predkosci, odejmujemy tez od predkosci z silnika
    currentSpeed += (velX - beforeX) * -std::sin(yawRad) + (velZ - beforeZ) * -std::cos(yawRad);
    barrels.update(walls);
}

/**
 * @brief Stawia traktor na ziemi i pochyla go zgodnie ze zboczem.
 *
 * Wysokosc bierzemy pod tylna osia. Pochylenie wynika z roznicy wysokosci miedzy przednia i tylna osia, a przechyl z
 * roznicy miedzy lewym i prawym kolem. Tu tez sprawdzamy, czy traktor jest na drodze.
 */
void GLWidget::updateGround()
{
    const float yawRad = static_cast<float>(tractorYaw * M_PI) / 180.0f;
    const float forwardX = -std::sin(yawRad);
    const float forwardZ = -std::cos(yawRad);
    const float rightX = -forwardZ;
    const float rightZ = forwardX;

    const float rear = terrain.height(xPos, zPos, yPos + wheelBottom);
    const float front = terrain.height(xPos + forwardX * wheelBase, zPos + forwardZ * wheelBase, rear);
    const float left = terrain.height(xPos - rightX * halfTrack, zPos - rightZ * halfTrack, rear);
    const float right = terrain.height(xPos + rightX * halfTrack, zPos + rightZ * halfTrack, rear);

    yPos = rear - wheelBottom;
    tractorPitch = static_cast<float>(std::atan2(front - rear, wheelBase) * 180.0 / M_PI);
    tractorRoll = static_cast<float>(std::atan2(left - right, 2.0f * halfTrack) * 180.0 / M_PI);
    onRoad = terrain.isRoad(xPos, zPos);
}

/**
 * @brief Rysuje jedno przednie kolo skrecone o kat wheelTurnRot.
 *
 * glRotatef obraca wokol poczatku ukladu, dlatego najpierw przesuwamy srodek kola do zera, obracamy je i przesuwamy
 * z powrotem. Minus przy kacie bierze sie stad, ze skret w lewo to u nas ujemne wheelTurnRot, a glRotatef obraca
 * w lewo przy kacie dodatnim.
 *
 * @param parts nazwy obiektow z Blendera, z ktorych sklada sie kolo
 * @param pz polozenie srodka kola na osi Z modelu
 */
void GLWidget::drawFrontWheel(const std::vector<std::string>& parts, const float pz)
{
    glPushMatrix();
    glTranslatef(frontWheelX, frontWheelY, pz);
    glRotatef(-wheelTurnRot, 0.0f, 1.0f, 0.0f);
    glRotatef(-wheelRotation, 0.0f, 0.0f, 1.0f);
    glTranslatef(-frontWheelX, -frontWheelY, -pz);
    tractorModel.drawParts(parts, true);
    glPopMatrix();
}

/**
 * @brief Rysuje oba tylne kola obracane razem wokol tylnej osi.
 *
 * Os obrotu jest rownolegla do Z, wiec wystarczy przesunac jej punkt (x, y) do zera i oba kola obracaja sie naraz.
 * Tylne kolo ma wiekszy promien, wiec na tej samej drodze obraca sie wolniej niz przednie.
 *
 * @param parts nazwy obiektow z Blendera, z ktorych skladaja sie tylne kola
 */
void GLWidget::drawRearWheels(const std::vector<std::string>& parts)
{
    glPushMatrix();
    glTranslatef(rearAxleX, rearWheelY, 0.0f);
    glRotatef(-wheelRotation * frontWheelRadius / rearWheelRadius, 0.0f, 0.0f, 1.0f);
    glTranslatef(-rearAxleX, -rearWheelY, 0.0f);
    tractorModel.drawParts(parts, true);
    glPopMatrix();
}

/**
 * @brief Sprawdza, czy dany klawisz jest teraz wcisniety.
 *
 * @param key klawisz do sprawdzenia
 * @return true, gdy klawisz jest w zbiorze pressedKeys
 *
 * @example
 * if (isPressed(Qt::Key_W)) cameraZ -= moveStep;
 */
bool GLWidget::isPressed(const Qt::Key key) const
{
    return pressedKeys.contains(key);
}
