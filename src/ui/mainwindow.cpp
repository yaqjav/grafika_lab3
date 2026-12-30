#include "mainwindow.h"
#include "../graphics/glwidget.h"

#include <QStatusBar>

/**
 * @brief Buduje glowne okno, wstawia scene OpenGL i pasek z opisem sterowania.
 *
 * Scena jest widgetem centralnym, wiec zajmuje cale okno. Fokus dajemy jej od razu, zeby klawisze dzialaly bez
 * klikniecia w srodek.
 *
 * @param parent okno rodzic, nullptr bo to okno glowne
 */
MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle("Grafika Komputerowa - 183848");
    resize(1000, 650);
    auto* scene = new GLWidget(this);
    setCentralWidget(scene); // rozciaga scene na calosc dostepnej przestrzeni okna
    scene->setFocus(); // przekazuje focus klawiatury do sceny by wasd dzialalo bez klikania w srodek okna
    statusBar()->showMessage(
        "W/S: gaz i hamulec | A/D: skret | R: od nowa | C/V: widok | B: z kabiny | I/J/K/L: kamera wokol | "
        "F2: wolna kamera (mysz) | Scroll: zoom | F3: debug | G: siatka | Home: reset widoku"
        );
}

MainWindow::~MainWindow() = default; /* generuje standardowy destruktor ktory zniszczy pola klasy i wywola destruktor
                                     klasy bazowej z której dziedziczy MainWindow */
