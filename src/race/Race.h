#pragma once

#include <QString>
#include <vector>

class QPainter;
class QRect;

/**
 * @brief Zasady wyscigu na czas: checkpointy, okrazenia, czasy i napisy na ekranie.
 *
 * Czas liczymy w tikach fizyki, 120 tikow to sekunda. Okrazenie zalicza sie dopiero, gdy gracz przejedzie po kolei
 * przez wszystkie checkpointy i przetnie linie mety, wiec nie da sie krecic w kolko przy starcie.
 */
class Race
{
public:
    Race();
    void reset();
    void addResult(const QString& name);
    [[nodiscard]] int total() const { return totalTicks; }
    static QString format(int ticks);
    void tick(bool throttle);
    void check(float oldX, float x, float z);
    void draw(QPainter& painter, const QRect& area) const;
    [[nodiscard]] bool isFinished() const { return finished; }

private:
    /// jeden zapisany wynik
    struct Result
    {
        int ticks; ///< czas calego wyscigu
        int bestLap; ///< najlepsze okrazenie w tym wyscigu
        QString name;
    };

    void keep(const Result& result);

    static constexpr const char* file = "../wyniki.txt"; ///< w folderze projektu, zeby przetrwal przebudowe

    /// niewidzialne kolko na drodze
    struct Checkpoint
    {
        float x, z;
    };

    /// w kolejnosci jazdy, zaden nie lezy na odcinku, ktory omija skrot przez stodole
    static constexpr Checkpoint checkpoints[] = {
        {-262.2f, 159.6f},
        {-104.9f, 106.3f},
        {100.2f, 81.3f},
        {-38.2f, 36.3f},
        {-267.5f, -12.1f},
        {127.5f, 27.9f},
        {240.8f, 117.9f},
    };
    static constexpr int checkpointCount = sizeof(checkpoints) / sizeof(checkpoints[0]);
    static constexpr float checkpointRadius = 16.0f; ///< z zapasem na cala szerokosc miedzy granicami
    static constexpr float finishX = 17.2f; ///< srodek namalowanej linii mety, przecinana w strone -X
    static constexpr float finishZ = 212.0f;

    int totalLaps = 3; ///< pozniej wybierane w menu
    int lap = 1;
    int next = 0; ///< numer nastepnego checkpointu
    int lapTicks = 0;
    int totalTicks = 0;
    bool started = false; ///< czas rusza z pierwszym gazem
    bool finished = false;
    std::vector<int> lapTimes; ///< czasy ukonczonych okrazen w tym wyscigu
    std::vector<Result> best; ///< piec najlepszych wynikow, zapisywane do pliku
    int recordLap = 0; ///< najlepsze okrazenie, 0 to jeszcze brak
};
