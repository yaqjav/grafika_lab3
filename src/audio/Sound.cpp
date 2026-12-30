#include "Sound.h"

#include <QAudioFormat>
#include <QDebug>
#include <QFile>
#include <QUrl>
#include <algorithm>
#include <cstring>

/**
 * @brief Wczytuje probke z pliku .wav (mono, 16 bit) i wygladza miejsce zapetlenia.
 *
 * Koniec probki nie pasuje idealnie do poczatku, co byloby slychac jako stukniecie. Dlatego ostatni kawalek mieszamy
 * z pierwszym (crossfade) i skracamy probke o ten kawalek.
 *
 * @param path sciezka do pliku .wav
 * @return true, gdy probke wczytano
 */
bool EngineStream::load(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QByteArray wav = file.readAll();

    const qsizetype chunk = wav.indexOf("data", 12);
    if (chunk < 0 || chunk + 8 > wav.size()) return false;
    quint32 size = 0;
    std::memcpy(&size, wav.constData() + chunk + 4, sizeof(size));
    size = std::min<quint32>(size, static_cast<quint32>(wav.size() - chunk - 8));
    samples.resize(size / sizeof(qint16));
    std::memcpy(samples.data(), wav.constData() + chunk + 8, samples.size() * sizeof(qint16));

    const size_t fade = std::min<size_t>(1000, samples.size() / 4);
    for (size_t i = 0; i < fade; i++)
    {
        const float t = static_cast<float>(i) / static_cast<float>(fade);
        samples[i] = static_cast<qint16>(samples[i] * t + samples[samples.size() - fade + i] * (1.0f - t));
    }
    samples.resize(samples.size() - fade);
    return !samples.empty();
}

/**
 * @brief Wypelnia bufor karty dzwiekowej kolejnymi probkami silnika.
 *
 * Gdy miejsce w probce wypada miedzy dwiema wartosciami, liczymy je interpolacja liniowa.
 *
 * @param data bufor do wypelnienia
 * @param maxSize rozmiar bufora w bajtach
 * @return liczba zapisanych bajtow
 */
qint64 EngineStream::readData(char* data, qint64 maxSize)
{
    if (samples.empty()) return 0;
    auto* out = reinterpret_cast<qint16*>(data);
    const qint64 count = maxSize / static_cast<qint64>(sizeof(qint16));
    const double length = static_cast<double>(samples.size());

    for (qint64 i = 0; i < count; i++)
    {
        currentRate += (targetRate - currentRate) * 0.001f; // bez skokow wysokosci
        const size_t a = static_cast<size_t>(position);
        const size_t b = (a + 1) % samples.size();
        const float t = static_cast<float>(position - static_cast<double>(a));
        out[i] = static_cast<qint16>(samples[a] + (samples[b] - samples[a]) * t);

        position += currentRate;
        if (position >= length) position -= length;
    }
    return count * static_cast<qint64>(sizeof(qint16));
}

/**
 * @brief Wlacza silnik na wolnych obrotach.
 */
void Sound::start()
{
    cheer.setAudioOutput(&cheerOutput);
    cheer.setSource(QUrl::fromLocalFile("../assets/sound/cheer.mp3"));

    if (!engine.load("../assets/sound/engine.wav"))
    {
        qWarning() << "Nie udalo sie wczytac dzwieku silnika";
        return;
    }
    engine.open(QIODevice::ReadOnly);

    QAudioFormat format;
    format.setSampleRate(22050);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    engineSink = std::make_unique<QAudioSink>(format);
    engineSink->setBufferSize(4096); // okolo 0.1 s, zeby silnik szybko reagowal
    engineSink->setVolume(engineVolume);
    engineSink->start(&engine);
}

/**
 * @brief Puszcza wiwaty od poczatku.
 */
void Sound::playCheer()
{
    cheer.setPosition(0);
    cheer.play();
}

/**
 * @brief Ustawia obroty silnika proporcjonalnie do predkosci.
 *
 * @param speedRatio predkosc jako czesc maksymalnej, od 0 do 1
 */
void Sound::setEngine(float speedRatio)
{
    engine.setRate(idleRate + (fullRate - idleRate) * std::clamp(speedRatio, 0.0f, 1.0f));
}
