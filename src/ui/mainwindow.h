#pragma once /* zapobiega ponownej definicji (redefinition error) gdy np. glwidget importuje scene.h ktore w srodku ma
include glwidget */

#include <QMainWindow>

/**
 * @brief Glowne okno aplikacji, trzyma scene OpenGL i pasek statusu.
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT // makro Qt
public:
    explicit MainWindow(QWidget* parent = nullptr); // nullptr - pusty wskaźnik, nie wskazuje na żaden obiekt w pamięci
    /* explicit blokuje przypadkową, niejawną konwersję pointera QWidget na obiekt MainWindow, bo to okno główne które
    nie siedzi w srodku innego */
    ~MainWindow() override; // nadpisany destruktor
};