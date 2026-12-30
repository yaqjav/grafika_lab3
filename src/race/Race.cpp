#include "Race.h"

#include <QPainter>
#include <algorithm>
#include <cmath>

/**
 * @brief Zaczyna wyscig od nowa. Najlepsze czasy zostaja.
 */
void Race::reset()
{
    lap = 1;
    next = 0;
    lapTicks = 0;
    totalTicks = 0;
    started = false;
    finished = false;
    lapTimes.clear();
}

/**
 * @brief Dolicza jeden tik do czasu okrazenia i czasu calkowitego.
 *
 * @param throttle true, gdy gracz trzyma gaz, pierwszy gaz uruchamia zegar
 */
void Race::tick(const bool throttle)
{
    if (throttle) started = true;
    if (!started || finished) return;
    lapTicks++;
    totalTicks++;
}

/**
 * @brief Po ruchu traktora zalicza checkpoint albo okrazenie.
 *
 * Checkpoint jest zaliczony, gdy traktor znajdzie sie w jego kolku. Meta to linia: liczy sie chwila, w ktorej X
 * traktora przechodzi przez finishX.
 *
 * @param oldX pozycja przed tikiem, os X
 * @param x pozycja po tiku, os X
 * @param z pozycja po tiku, os Z
 */
void Race::check(const float oldX, const float x, const float z)
{
    if (finished) return;

    if (next < checkpointCount)
    {
        if (std::hypot(x - checkpoints[next].x, z - checkpoints[next].z) <= checkpointRadius) next++;
        return;
    }

    if (oldX <= finishX || x > finishX || std::abs(z - finishZ) > checkpointRadius) return;
    next = 0;
    lapTimes.push_back(lapTicks);
    if (lap < totalLaps)
    {
        lap++;
        lapTicks = 0;
        return;
    }
    finished = true;
    best.push_back(totalTicks);
    std::sort(best.begin(), best.end());
    if (best.size() > 5) best.resize(5);
}

/**
 * @brief Zamienia liczbe tikow na napis minuty:sekundy.setne.
 */
QString Race::format(const int ticks)
{
    const int hundredths = ticks * 100 / 120;
    return QString("%1:%2.%3")
        .arg(hundredths / 6000)
        .arg(hundredths / 100 % 60, 2, 10, QChar('0'))
        .arg(hundredths % 100, 2, 10, QChar('0'));
}

/**
 * @brief Rysuje napisy wyscigu.
 *
 * W prawym gornym rogu sa czasy i piec najlepszych wynikow, w lewym dolnym miejsce na niespodzianke i numer
 * okrazenia. Po mecie na srodku pojawia sie wynik.
 *
 * @param painter painter otwarty na widgecie gry
 * @param area prostokat calego widgetu
 */
void Race::draw(QPainter& painter, const QRect& area) const
{
    const QRect inner = area.adjusted(16, 16, -16, -16);

    QString times = QString("Okr\u0105\u017cenie  %1\nCa\u0142kowity  %2\n")
                        .arg(format(lapTicks), format(totalTicks));
    for (size_t i = 0; i < lapTimes.size(); i++)
        times += QString("\nOkr. %1  %2").arg(i + 1).arg(format(lapTimes[i]));
    times += "\n\nNajlepsze";
    for (size_t i = 0; i < 5; i++)
        times += QString("\n%1.  %2").arg(i + 1).arg(i < best.size() ? format(best[i]) : QString("-:--.--"));

    const QString laps = QString("Okr\u0105\u017cenie %1/%2\nCheckpoint %3/%4")
                             .arg(lap)
                             .arg(totalLaps)
                             .arg(next)
                             .arg(checkpointCount);
    const QRect item(inner.left(), inner.bottom() - 200, 120, 120);

    painter.setFont(QFont("Consolas", 20, QFont::Bold));
    painter.fillRect(item, QColor(0, 0, 0, 100));
    // napis dwa razy: czarny cien i bialy tekst, zeby bylo widac na jasnym niebie
    for (const int shadow : {2, 0})
    {
        painter.setPen(shadow ? Qt::black : Qt::white);
        painter.drawText(inner.translated(shadow, shadow), Qt::AlignRight | Qt::AlignTop, times);
        painter.drawText(inner.translated(shadow, shadow), Qt::AlignLeft | Qt::AlignBottom, laps);
        painter.drawText(item.translated(shadow, shadow), Qt::AlignCenter, "SPACJA");
    }
    painter.drawRect(item);

    if (!finished) return;
    painter.setFont(QFont("Arial", 32, QFont::Bold));
    const QString result = QString("META!  %1\nR - jeszcze raz").arg(format(totalTicks));
    for (const int shadow : {3, 0})
    {
        painter.setPen(shadow ? Qt::black : Qt::white);
        painter.drawText(area.translated(shadow, shadow), Qt::AlignCenter, result);
    }
}
