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
 * Timer co 16 ms to nasza petla gry (okolo 60 klatek na sekunde). Dzieki niemu rysowanie i ruch nie zaleza od tego, czy
 * gracz akurat cos nacisnal, tylko dzieja sie w stalym rytmie.
 *
 * @param parent okno rodzic, nullptr gdy widget jest samodzielny
 *
 * @example
 * auto* scene = new GLWidget(this);
 */
GLWidget::GLWidget(QWidget* parent) : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    connect(
        &gameTimer, &QTimer::timeout, this, [this]()
        {
            updateCamera();
            update();
        }
    );
    gameTimer.start(16);
}

/**
 * @brief Jednorazowa konfiguracja OpenGL, czyli odpowiednik SetupRC z gl_template.c.
 *
 * Wlacza test glebokosci, swiatlo, materialy i wczytuje modele z dysku. Robimy to tutaj, a nie w konstruktorze, bo
 * dopiero w tym miejscu Qt ma gotowy kontekst OpenGL.
 *
 * //? 1. wlacz funkcje OpenGL, glebie, tekstury i swiatlo
 * //? 2. ustaw skladowe swiatla i material z koloru wierzcholka
 * //? 3. wczytaj model traktora i swiata, przy bledzie pokaz okno
 */
void GLWidget::initializeGL()
{
    initializeOpenGLFunctions();
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glEnable(GL_DEPTH_TEST);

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

    // preload ciapka i swiata
    const auto pathTractor = std::string("../assets/c330.obj");
    if (const bool success = tractorModel.loadModel(pathTractor); !success)
        QMessageBox::critical(this, "Error", "Nie udalo sie odczytac pliku traktora.");
    const auto pathWorld = std::string("../assets/world.obj");
    if (const bool success = worldModel.loadModel(pathWorld); !success)
        QMessageBox::critical(this, "Error", "Nie udalo sie odczytac pliku swiata.");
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
 *
 * //? 1. wyczysc kolor i bufor glebokosci
 * //? 2. ustaw projekcje perspektywiczna z aktualnym FOV
 * //? 3. ustaw kamere (pitch, yaw, przesuniecie) i swiatlo
 * //? 4. narysuj scene z obrotem modelu, potem debug
 */
void GLWidget::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(static_cast<double>(fieldOfView), aspectRatio, 1.0, 400.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glRotatef(-cameraPitch, 1.0f, 0.0f, 0.0f);
    glRotatef(-cameraYaw, 0.0f, 1.0f, 0.0f);
    glTranslatef(-cameraX, -cameraY, -cameraZ);

    constexpr GLfloat lightDirection[] = {1.0f, 1.0f, 2.0f, 0.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, lightDirection);

    glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

    glPushMatrix();
    glRotatef(xRot, 1.0f, 0.0f, 0.0f);
    glRotatef(yRot, 0.0f, 1.0f, 0.0f);
    glRotatef(zRot, 0.0f, 0.0f, 1.0f);

    drawScene();
    glPopMatrix();

    drawDebugOverlay();
}

/**
 * @brief Rysuje obiekty sceny, czyli swiat i traktor.
 *
 * Wydzielone z paintGL, zeby paintGL zajmowal sie tylko kamera i projekcja, a tu byla sama zawartosc swiata.
 */
void GLWidget::drawScene()
{
    // przestrzeń
    worldModel.draw();

    glPushMatrix();
    // traktorek
    tractorModel.draw();
    glTranslatef(0.0f, 1.5f, 0.0f);
    glPopMatrix();
}

/**
 * @brief Rysuje tekstowa nakladke debug (pozycja kamery, FOV, siatka), pokazywana pod F3.
 *
 * Inspirowane Minecraftem. Tekst rysuje QPainter, a ten potrzebuje wylaczonego swiatla i testu glebokosci, wiec
 * wylaczamy je na czas rysowania i przywracamy na koncu. Gdy showDebug jest false, nie ruszamy stanu OpenGL w ogole.
 *
 * //? 1. wyjdz od razu, jesli showDebug jest false
 * //? 2. wylacz swiatlo i glebie, narysuj tekst QPainterem
 * //? 3. przywroc swiatlo i glebie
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
                             "FOV: %9 | Aspect: %10 | Wireframe: %11"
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
                         .arg(wireframe ? "ON" : "OFF");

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

    // reset
    case Qt::Key_Home:
        xRot = 0.0f;
        yRot = 0.0f;
        zRot = 0.0f;
        cameraX = 5.0f;
        cameraY = 3.0f;
        cameraZ = 4.0f;
        cameraYaw = 52.0f;
        cameraPitch = -10.0f;
        fieldOfView = 50.0f;
        wireframe = false;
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
 * Lewy przesuwa kamere w X i Z, srodkowy w Y, prawy obraca (yaw i pitch). Przyciski sprawdzamy osobnymi if, tak jak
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
        cameraX += dx * mousePanSpeed;
        cameraZ += dy * mousePanSpeed;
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
 * @brief Jeden tik petli gry, tu beda czytane klawisze ruchu traktora.
 *
 * Kamera jest sterowana myszka, wiec funkcja jest na razie pusta. Od kroku 29.12 czyta pressedKeys co klatke i porusza
 * traktorem.
 */
void GLWidget::updateCamera()
{
    // kamera jest sterowana myszka, a klawisze ruchu traktora dojda tutaj od kroku 29.12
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
