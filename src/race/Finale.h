#pragma once

#include <QString>

#include "graphics/Model.h"
#include "graphics/Terrain.h"

class QKeyEvent;
class QPainter;
class QRect;
class Race;

/**
 * @brief Scena po mecie: puchar soltysa wyjezdza z ziemi, mapa sie trzesie, obok kreca sie krowy.
 *
 * Potem Enter otwiera wpisywanie nicku, a wynik trafia do listy najlepszych.
 */
class Finale
{
public:
    bool load();
    void reset();
    void tick(bool tractorStopped, float x, float ground, float z, float yaw, const Terrain& terrain);
    bool keyPress(const QKeyEvent* event, Race& race);
    void draw() const;
    void drawText(QPainter& painter, const QRect& area, const Race& race) const;
    [[nodiscard]] bool isActive() const { return state != State::off; }
    [[nodiscard]] float shake(float speed) const;
    /// true tylko w tym jednym tiku, w ktorym puchar dojechal na gore
    [[nodiscard]] bool justRisen() const { return isActive() && ticks == riseTicks; }

private:
    /// kolejne etapy: nic, puchar na ekranie, wpisywanie nicku, zapisane
    enum class State { off, show, name, done };

    void drawCow(float side, float height) const;

    Model cup;
    Model cow;
    State state = State::off;
    QString nick;
    int ticks = 0; ///< tiki od poczatku sceny
    float baseX = 0.0f; ///< miejsce pucharu
    float baseY = 0.0f;
    float baseZ = 0.0f;
    float facing = 0.0f; ///< kierunek traktora, puchar stoi przodem do niego
    float cowX = 0.0f; ///< srodek i spod modelu krowy, zeby obracala sie wokol siebie
    float cowY = 0.0f;
    float cowZ = 0.0f;
    float leftGround = 0.0f; ///< o ile grunt pod lewa krowa jest wyzej niz pod pucharem
    float rightGround = 0.0f;

    static constexpr int riseTicks = 480; ///< wyjezdzanie z ziemi, 4 s
    static constexpr float cupScale = 10.0f; ///< model ma okolo 1.1 wysokosci
    static constexpr float cupDistance = 18.0f; ///< ile przed tylna osia traktora
    static constexpr float cowSide = 10.0f; ///< jak daleko od pucharu w bok stoja krowy
    static constexpr float shakeSize = 0.35f;
};
