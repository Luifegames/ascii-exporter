cmake_minimum_required(VERSION 3.21)
project(AsciiTools VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Concurrent LinguistTools)

# macOS: los SDK nuevos de Xcode ya no traen el framework AGL, pero Qt 6.8 lo sigue
# enlazando ("ld: framework 'AGL' not found"). La app no lo usa: se quita de la lista.
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
    get_target_property(_gl_libs WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
    if(_gl_libs)
        list(FILTER _gl_libs EXCLUDE REGEX "AGL")
        set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${_gl_libs}")
    endif()
endif()

# Codigo comun a ambas versiones
set(COMMON_SOURCES
    src/main.cpp
    src/AsciiRenderer.h      src/AsciiRenderer.cpp
    src/PreviewWidget.h      src/PreviewWidget.cpp
    src/ColorButton.h        src/ColorButton.cpp
    src/MainWindow.h         src/MainWindow.cpp
    resources/resources.qrc
)

# Icono del .exe. Se compila aparte con windres porque el compilador de recursos
# de MinGW falla con rutas que contienen espacios (p. ej. "Ascii Previewer").
if(WIN32)
    if(MINGW)
        find_program(WINDRES_EXE NAMES windres windres.exe REQUIRED)
        set(APP_RES_OBJ ${CMAKE_CURRENT_BINARY_DIR}/app_res.o)
        add_custom_command(
            OUTPUT ${APP_RES_OBJ}
            COMMAND ${WINDRES_EXE} -i app.rc -o ${APP_RES_OBJ}
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/resources
            DEPENDS resources/app.rc resources/icon.ico
            VERBATIM)
        list(APPEND COMMON_SOURCES ${APP_RES_OBJ})
    else()
        list(APPEND COMMON_SOURCES resources/app.rc)
    endif()
endif()

# Icono de macOS (.icns dentro del bundle .app)
if(APPLE)
    set(MAC_ICON ${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.icns)
    set_source_files_properties(${MAC_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()

# Solo la version de pago lleva el codigo de exportacion:
# la version gratis ni siquiera lo contiene en el ejecutable.
set(PRO_SOURCES
    src/Exporter.h           src/Exporter.cpp
)

function(ascii_target name display_name edition_pro)
    if(edition_pro)
        qt_add_executable(${name} WIN32 MACOSX_BUNDLE ${COMMON_SOURCES} ${PRO_SOURCES} ${MAC_ICON})
        target_compile_definitions(${name} PRIVATE ASCII_PRO=1)
    else()
        qt_add_executable(${name} WIN32 MACOSX_BUNDLE ${COMMON_SOURCES} ${MAC_ICON})
    endif()
    target_compile_definitions(${name} PRIVATE APP_VERSION="${PROJECT_VERSION}" APP_NAME="${display_name}")
    target_link_libraries(${name} PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::Concurrent)
    if(MINGW)
        target_compile_options(${name} PRIVATE -O2)
    endif()
    if(APPLE)
        string(TOLOWER "${name}" lower_name)
        set_target_properties(${name} PROPERTIES
            MACOSX_BUNDLE_BUNDLE_NAME "${display_name}"
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.luife.${lower_name}"
            MACOSX_BUNDLE_ICON_FILE icon.icns
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")
    endif()
    install(TARGETS ${name} BUNDLE DESTINATION . RUNTIME DESTINATION bin)
endfunction()

ascii_target(AsciiRenderer "ASCII Renderer" OFF)   # Version gratis: solo previsualiza
ascii_target(AsciiExporter "ASCII Exporter" ON)    # Version de pago: previsualiza + exporta

# Traducciones (texto base en ingles). Se compilan a .qm con lrelease y se incrustan
# en ambos .exe bajo :/i18n. Para actualizarlas: python tools/i18n.py
# (No se usa qt_add_translations porque falla con rutas que contienen espacios.)
set(TS_FILES
    translations/ascii_es.ts
    translations/ascii_pt.ts
    translations/ascii_fr.ts
    translations/ascii_de.ts
    translations/ascii_it.ts
)
set(QM_FILES)
foreach(ts IN LISTS TS_FILES)
    get_filename_component(qm_name ${ts} NAME_WE)
    set(qm ${CMAKE_CURRENT_BINARY_DIR}/i18n/${qm_name}.qm)
    add_custom_command(
        OUTPUT ${qm}
        COMMAND Qt6::lrelease -silent ${CMAKE_CURRENT_SOURCE_DIR}/${ts} -qm ${qm}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${ts}
        VERBATIM)
    list(APPEND QM_FILES ${qm})
endforeach()

foreach(target IN ITEMS AsciiRenderer AsciiExporter)
    qt_add_resources(${target} "translations_${target}"
        PREFIX "/i18n"
        BASE ${CMAKE_CURRENT_BINARY_DIR}/i18n
        FILES ${QM_FILES})
endforeach()
