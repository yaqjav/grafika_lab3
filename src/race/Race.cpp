#include "Race.h"

#include <QFile>
#include <QPainter>
#include <QTextStream>
#include <algorithm>
#include <cmath>

/**
 * @brief Wczytuje zapisane wyniki. Linia w pliku to: okrazenia, czas, najlepsze okrazenie, nick.
 *
 * Bierzemy tylko wyniki z ta sama liczba okrazen, bo inaczej czasow nie da sie porownac.
 */
Race::Race()
{
    QFile input(file);
    if (!input.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream in(&input);
    while (!in.atEnd())
    {
        const QString line = in.readLine();
        const int lapsInFile = line.section(' ', 0, 0).toInt();
        const int ticks = line.section(' ', 1, 1).toInt();
        const int bestLap = line.section(' ', 2, 2).toInt();
        if (lapsInFile == totalLaps && ticks > 0) keep({ticks, bestLap, line.section(' ', 3)});
    }
}

/**
 * @brief Wstawia wynik na liste, zostawia piec najlepszych i pamieta rekord okrazenia.
 */
void Race::keep(const Result& result)
{
    if (result.bestLap > 0 && (recordLap == 0 || result.bestLap < recordLap)) recordLap = result.bestLap;
    best.push_back(result);
    std::sort(best.begin(), best.end(), [](const Result& a, const Result& b) { return a.ticks < b.ticks; });
    if (best.size() > 5) best.resize(5);
}

/**
 * @brief Zapisuje wynik skonczonego wyscigu pod podanym nickiem i dopisuje go do pliku.
 */
void Race::addResult(const QString& name)
{
    if (!finished || lapTimes.empty()) return;
    const Result result{totalTicks, *std::min_element(lapTimes.begin(), lapTimes.end()), name};
    keep(result);

    QFile output(file);
    if (!output.open(QIODevice::Append | QIODevice::Text)) return;
    QTextStream out(&output);
    out << totalLaps << ' ' << result.ticks << ' ' << result.bestLap << ' ' << result.name << '\n';
}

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
    if (recordLap == 0 || lapTicks < recordLap) recordLap = lapTicks;
    if (lap < totalLaps)
    {
        lap++;
        lapTicks = 0;
        return;
    }
    finished = true; // wynik zapisujemy dopiero po wpisaniu nicku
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
 * okrazenia.
 *
 * @param painter painter otwarty na widgecie gry
 * @param area prostokat calego widgetu
 */
void Race::draw(QPainter& painter, const QRect& area) const
{
    const QRect inner = area.adjusted(16, 16, -16, -16);

    const QString none = "-:--.--";
    QString times = QString("Okr\u0105\u017cenie  %1  (rekord %2)\nCa\u0142kowity  %3  (rekord %4)\n")
                        .arg(format(lapTicks), recordLap ? format(recordLap) : none,
                             format(totalTicks), best.empty() ? none : format(best[0].ticks));
    for (size_t i = 0; i < lapTimes.size(); i++)
        times += QString("\nOkr. %1  %2").arg(i + 1).arg(format(lapTimes[i]));
    times += "\n\nNajlepsze";
    for (size_t i = 0; i < 5; i++)
        times += i < best.size() ? QString("\n%1.  %2  %3").arg(i + 1).arg(format(best[i].ticks), best[i].name)
                                 : QString("\n%1.  %2").arg(i + 1).arg(none);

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
}
