cmake_minimum_required(VERSION 3.19)
project(grafika_lab3 LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets Multimedia)

find_package(OpenGL REQUIRED)
list(APPEND CMAKE_PREFIX_PATH "C:/libs/assimp")
find_package(assimp REQUIRED)

qt_standard_project_setup()

qt_add_executable(grafika_lab3
        WIN32 MACOSX_BUNDLE
        src/main.cpp
        src/ui/mainwindow.cpp
        src/ui/mainwindow.h
        src/graphics/glwidget.cpp
        src/graphics/glwidget.h
        src/graphics/Mesh.cpp
        src/graphics/Mesh.h
        src/graphics/GraphStructs.h
        src/graphics/Model.cpp
        src/graphics/Model.h
        src/graphics/Terrain.cpp
        src/graphics/Terrain.h
        src/audio/Sound.cpp
        src/audio/Sound.h
        src/physics/Collision.cpp
        src/physics/Collision.h
        src/physics/Barrels.cpp
        src/physics/Barrels.h
        src/race/Race.cpp
        src/race/Race.h
        src/race/Finale.cpp
        src/race/Finale.h
)

target_compile_features(grafika_lab3 PRIVATE cxx_std_17)

target_include_directories(grafika_lab3 PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_compile_options(grafika_lab3 PRIVATE
        "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/utf-8>"
)

target_link_libraries(grafika_lab3
        PRIVATE
        Qt6::Widgets
        Qt6::OpenGL
        Qt6::OpenGLWidgets
        Qt6::Multimedia
        OpenGL::GL
        OpenGL::GLU
        assimp::assimp
)

add_custom_command(TARGET grafika_lab3 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:assimp::assimp>
        $<TARGET_FILE_DIR:grafika_lab3>
)

# Kopiuje folder assets/ (c330.obj, c330.mtl i późniejsze tekstury) obok pliku .exe przy każdym buildzie
add_custom_command(TARGET grafika_lab3 POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:grafika_lab3>/assets"
        VERBATIM
)

install(TARGETS grafika_lab3
        BUNDLE DESTINATION .
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

# Keep the executable runnable from CLion and directly from its build directory.
if (WIN32)
    get_filename_component(grafika_lab3_COMPILER_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    add_custom_command(TARGET grafika_lab3 POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=${grafika_lab3_COMPILER_BIN};$ENV{PATH}"
            "$<TARGET_FILE:Qt6::windeployqt>"
            --no-translations --compiler-runtime
            "$<TARGET_FILE:grafika_lab3>"
            VERBATIM
    )
    if (MINGW)
        add_custom_command(TARGET grafika_lab3 POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${grafika_lab3_COMPILER_BIN}/libgcc_s_seh-1.dll"
                "${grafika_lab3_COMPILER_BIN}/libstdc++-6.dll"
                "${grafika_lab3_COMPILER_BIN}/libwinpthread-1.dll"
                "$<TARGET_FILE_DIR:grafika_lab3>"
                VERBATIM
        )
    endif ()
endif ()

qt_generate_deploy_app_script(
        TARGET grafika_lab3
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})