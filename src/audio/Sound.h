#pragma once

#include <QAudioOutput>
#include <QAudioSink>
#include <QIODevice>
#include <QMediaPlayer>
#include <QString>
#include <atomic>
#include <memory>
#include <vector>

/**
 * @brief Zapetlona probka silnika odtwarzana z dowolna predkoscia.
 *
 * Karta dzwiekowa sama prosi o kolejne porcje dzwieku przez readData. Czytamy probke z krokiem rate: krok wiekszy od
 * jednego daje wyzszy i szybszy warkot, mniejszy od jednego nizszy.
 */
class EngineStream : public QIODevice
{
public:
    bool load(const QString& path);
    void setRate(float rate) { targetRate = rate; }
    [[nodiscard]] bool isSequential() const override { return true; }
    [[nodiscard]] qint64 bytesAvailable() const override { return 1 << 16; }

protected:
    qint64 readData(char* data, qint64 maxSize) override;
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    std::vector<qint16> samples; ///< probka mono 16 bit
    double position = 0.0; ///< miejsce w probce, moze byc miedzy dwiema probkami
    float currentRate = 0.95f; ///< aktualny krok, dochodzi plynnie do targetRate
    std::atomic<float> targetRate{0.95f}; ///< atomic, bo dzwiek moze czytac inny watek
};

/**
 * @brief Dzwieki gry: silnik traktora i wiwaty na mecie.
 */
class Sound
{
public:
    void start();
    void setEngine(float speedRatio);
    void playCheer();
    void stopCheer() { cheer.stop(); }

private:
    EngineStream engine;
    std::unique_ptr<QAudioSink> engineSink; ///< wyjscie dzwieku silnika
    QAudioOutput cheerOutput; ///< wyjscie dla wiwatow
    QMediaPlayer cheer; ///< odtwarza mp3, sam je dekoduje

    static constexpr float engineVolume = 0.8f;
    static constexpr float idleRate = 0.95f; ///< wysokosc dzwieku na postoju
    static constexpr float fullRate = 2.1f; ///< wysokosc dzwieku przy pelnej predkosci
};
