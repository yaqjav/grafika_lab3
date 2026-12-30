#include "Finale.h"

#include <windows.h>
#include <GL/gl.h>

#include <QKeyEvent>
#include <QPainter>
#include <algorithm>
#include <cmath>

#include "Race.h"

/**
 * @brief Wczytuje puchar i krowe. Trzeba to wolac, gdy kontekst OpenGL juz istnieje.
 *
 * @return false, gdy ktoregos pliku nie udalo sie odczytac
 */
bool Finale::load()
{
    if (!cup.loadModel("../assets/puchar/puchar_soltysa.obj")) return false;
    if (!cow.loadModel("../assets/cow/cow.obj")) return false;

    // krowa w pliku stoi daleko od poczatku ukladu, wiec szukamy jej srodka
    QVector3D low(1.0e9f, 1.0e9f, 1.0e9f);
    QVector3D high = -low;
    for (const auto& mesh : cow.getMeshes())
        for (const auto& v : mesh.vertices)
            for (int axis = 0; axis < 3; axis++)
            {
                low[axis] = std::min(low[axis], v.Position[axis]);
                high[axis] = std::max(high[axis], v.Position[axis]);
            }
    cowX = (low.x() + high.x()) / 2.0f;
    cowY = (low.y() + high.y()) / 2.0f;
    cowZ = low.z(); // w tym pliku os pionowa to Z, wiec spod krowy to najmniejsze Z
    return true;
}

/**
 * @brief Chowa scene, uzywane przy starcie od nowa.
 */
void Finale::reset()
{
    state = State::off;
    ticks = 0;
    nick.clear();
}

/**
 * @brief Jeden tik sceny. Zaczyna ja, gdy traktor po mecie stanie.
 *
 * @param tractorStopped true, gdy wyscig sie skonczyl i traktor juz stoi
 * @param x tylna os traktora, os X
 * @param ground wysokosc ziemi pod traktorem
 * @param z tylna os traktora, os Z
 * @param yaw kierunek traktora w stopniach
 * @param terrain wysokosc ziemi
 */
void Finale::tick(
    const bool tractorStopped, const float x, const float ground, const float z, const float yaw,
    const Terrain& terrain
)
{
    if (state != State::off)
    {
        ticks++;
        return;
    }
    if (!tractorStopped) return;

    const float rad = static_cast<float>(yaw * M_PI) / 180.0f;
    baseX = x - std::sin(rad) * cupDistance;
    baseZ = z - std::cos(rad) * cupDistance;
    baseY = terrain.height(baseX, baseZ, ground);
    // krowy stoja w bok od pucharu, a teren tam moze byc wyzej albo nizej
    const float sideX = std::cos(rad) * cowSide;
    const float sideZ = -std::sin(rad) * cowSide;
    leftGround = terrain.height(baseX - sideX, baseZ - sideZ, baseY) - baseY;
    rightGround = terrain.height(baseX + sideX, baseZ + sideZ, baseY) - baseY;
    facing = yaw;
    ticks = 0;
    state = State::show;
}

/**
 * @brief Przesuniecie kamery przy trzesieniu, mocne na poczatku i gasnace, gdy puchar dojedzie na gore.
 *
 * @param speed czestotliwosc drgan, inna dla X i Y daje nierowny ruch
 * @return przesuniecie w jednostkach swiata
 */
float Finale::shake(const float speed) const
{
    if (!isActive() || ticks >= riseTicks) return 0.0f;
    return shakeSize * (1.0f - static_cast<float>(ticks) / riseTicks) * std::sin(ticks * speed);
}

/**
 * @brief Obsluguje Enter, Esc i pisanie nicku.
 *
 * @param event zdarzenie klawiatury
 * @param race tu trafia wynik z nickiem
 * @return true, gdy klawisz zostal zuzyty i gra ma go zignorowac
 */
bool Finale::keyPress(const QKeyEvent* event, Race& race)
{
    const bool enter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;

    if (state == State::show && enter)
    {
        state = State::name;
        return true;
    }
    if (state != State::name) return false;

    if (enter)
    {
        race.addResult(nick.trimmed().isEmpty() ? QString("Gracz") : nick.trimmed());
        state = State::done;
    }
    else if (event->key() == Qt::Key_Escape)
    {
        state = State::done;
    }
    else if (event->key() == Qt::Key_Backspace)
    {
        nick.chop(1);
    }
    else if (nick.size() < 12 && !event->text().isEmpty() && event->text()[0].isPrint())
    {
        nick += event->text();
    }
    return true;
}

/**
 * @brief Rysuje jedna krowe obok pucharu, obracajaca sie wokol wlasnej osi.
 *
 * @param side przesuniecie w bok od pucharu, ujemne to lewa strona
 * @param height wysokosc wzgledem spodu pucharu: grunt pod krowa minus to, co jeszcze jest pod ziemia
 */
void Finale::drawCow(const float side, const float height) const
{
    glPushMatrix();
    glTranslatef(side, height, 0.0f);
    glRotatef(static_cast<float>(ticks % 360) * (side < 0.0f ? 1.0f : -1.0f), 0.0f, 1.0f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f); // stawiamy krowe na nogi: os Z modelu idzie do gory
    glTranslatef(-cowX, -cowY, -cowZ);
    cow.draw();
    glPopMatrix();
}

/**
 * @brief Rysuje puchar i krowy.
 *
 * Wszystko startuje pod ziemia i jedzie do gory. To, co jest pod ziemia, zaslania test glebokosci.
 */
void Finale::draw() const
{
    if (!isActive()) return;

    const float t = std::min(static_cast<float>(ticks) / riseTicks, 1.0f);
    const float hidden = -(1.0f - t * t * (3.0f - 2.0f * t)) * 1.2f * cupScale;

    glPushMatrix();
    glTranslatef(baseX, baseY, baseZ);
    glRotatef(facing, 0.0f, 1.0f, 0.0f); // napis jest po stronie +Z, czyli w strone traktora

    glPushMatrix();
    glTranslatef(0.0f, hidden, 0.0f);
    glScalef(cupScale, cupScale, cupScale);
    cup.draw();
    glPopMatrix();

    drawCow(-cowSide, leftGround + hidden);
    drawCow(cowSide, rightGround + hidden);
    glPopMatrix();
}

/**
 * @brief Rysuje napisy sceny u gory ekranu, zeby nie zaslanialy pucharu.
 *
 * @param painter painter otwarty na widgecie gry
 * @param area prostokat calego widgetu
 * @param race stad bierzemy czas na mecie
 */
void Finale::drawText(QPainter& painter, const QRect& area, const Race& race) const
{
    if (!isActive()) return;

    QString text = QString("META!  %1\n").arg(Race::format(race.total()));
    if (state == State::show) text += "Enter - zapisz wynik";
    else if (state == State::name) text += QString("Tw\u00f3j nick: %1_\nEnter - zapisz, Esc - pomi\u0144").arg(nick);
    else text += "R - jeszcze raz";

    painter.setFont(QFont("Arial", 32, QFont::Bold));
    for (const int shadow : {3, 0})
    {
        painter.setPen(shadow ? Qt::black : Qt::white);
        painter.drawText(area.translated(shadow, shadow + 24), Qt::AlignHCenter | Qt::AlignTop, text);
    }
}
