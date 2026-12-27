#include "ui/mainwindow.h"

#include <QApplication>
#include <QSurfaceFormat>

/**
 * @brief Punkt startowy programu, ustawia format OpenGL i pokazuje okno.
 *
 * Format trzeba ustawic przed utworzeniem QApplication, bo Qt czyta go przy tworzeniu pierwszego okna z OpenGL.
 *
 * //? 1. ustaw OpenGL 2.1 bez profilu i 24 bity bufora glebokosci
 * //? 2. utworz aplikacje i glowne okno
 * //? 3. uruchom petle zdarzen Qt
 *
 * @param argc liczba argumentow z linii polecen
 * @param argv argumenty z linii polecen
 * @return kod wyjscia aplikacji
 */
int main(int argc, char *argv[])
{
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setVersion(2, 1); // wsparcie klasycznego opengl
    format.setProfile(QSurfaceFormat::NoProfile); // opengl 2.1 nie ma jeszcze podzialu na core i compability
    format.setDepthBufferSize(24); /* zgodnie z standardem 24 bity na piksel aby Z-buforowi pamiec żeby ściany się
                                   wzajemnie przenikały w kolejności rysowania z .obj, unikniemy migających trójkątów.*/
    QSurfaceFormat::setDefaultFormat(format);

    QApplication application(argc, argv);
    MainWindow window;
    window.show();

    return QApplication::exec();
}
