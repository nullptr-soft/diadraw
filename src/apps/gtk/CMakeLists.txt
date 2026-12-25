# DiaDraw for Linux: a gtkmm 4 shell over the C++ core. Built with DIADRAW_BUILD_GTK
# (on by default on Linux when gtkmm-4.0 is found; on macOS pass -DDIADRAW_BUILD_GTK=ON after
# `brew install gtkmm4`): diadraw-build/<preset>/apps/gtk/diadraw-gtk.

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0)
# The bundled font goes to Pango through fontconfig where Pango is older than 1.56 (painter.cpp).
pkg_check_modules(PANGO REQUIRED pango)
set(diadraw_gtk_fontconfig OFF)
if(NOT APPLE AND PANGO_VERSION VERSION_LESS 1.56)
  pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)
  set(diadraw_gtk_fontconfig ON)
endif()

if(NOT TARGET diadraw_cloud)
  message(FATAL_ERROR "DiaDraw for Linux needs libcurl for Google Drive and OneDrive: install libcurl4-openssl-dev (or libcurl-devel)")
endif()

add_executable(diadraw_gtk
  src/main.cpp
  src/window.cpp
  src/presentation.cpp
  src/window_build.cpp
  src/window_files.cpp
  src/window_script.cpp
  src/menus.cpp
  src/canvas_view.cpp
  src/canvas_accessible.cpp
  src/inspector.cpp
  src/steps_panel.cpp
  src/add_panel.cpp
  src/field_controls.cpp
  src/style_panel.cpp
  src/painter.cpp
  src/cloud_dialog.cpp
  src/text_folds.cpp
  src/text_completion.cpp)
set_target_properties(diadraw_gtk PROPERTIES OUTPUT_NAME diadraw-gtk)
target_link_libraries(diadraw_gtk PRIVATE diadraw diadraw_host diadraw_cloud diadraw_export PkgConfig::GTKMM)
# About's logo when the app runs from the build tree, before its icons are installed.
# The same for the bundled font (Inter, which layout measures text in).
target_compile_definitions(diadraw_gtk PRIVATE
                           DIADRAW_SOURCE_ICON="${CMAKE_CURRENT_SOURCE_DIR}/../icons/hicolor/128.png"
                           DIADRAW_SOURCE_FONT="${PROJECT_SOURCE_DIR}/assets/fonts/Inter.ttc")
if(diadraw_gtk_fontconfig)
  target_link_libraries(diadraw_gtk PRIVATE PkgConfig::FONTCONFIG)
endif()
if(APPLE)
  target_link_libraries(diadraw_gtk PRIVATE objc)
endif()

# Installed layout (GNU): the app, its desktop entry, file type, AppStream data and icons, its
# licence and credits in share/diadraw (kept by the Flatpak, which drops share/doc). draw.io's
# stencil sets are not installed: their licence restricts them (assets/NOTICE).
include(GNUInstallDirs)
set(app_id com.diadraw.DiaDraw)
install(TARGETS diadraw_gtk RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT app)
install(FILES data/${app_id}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT app)
install(FILES data/${app_id}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo COMPONENT app)
install(FILES data/${app_id}.mime.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages RENAME ${app_id}.xml
        COMPONENT app)
set(icons "${CMAKE_CURRENT_SOURCE_DIR}/../icons")
foreach(size 16 24 32 48 64 128 256 512)
  install(FILES ${icons}/hicolor/${size}.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
          RENAME ${app_id}.png COMPONENT app)
endforeach()
install(FILES ${icons}/diadraw.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME ${app_id}.svg COMPONENT app)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" "${PROJECT_SOURCE_DIR}/docs/credits.md"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/diadraw COMPONENT app)
# Inter, the font the canvas draws in and layout measures text in (painter.cpp), with its licence.
install(FILES "${PROJECT_SOURCE_DIR}/assets/fonts/Inter.ttc" "${PROJECT_SOURCE_DIR}/assets/fonts/OFL.txt"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/diadraw/fonts COMPONENT app)

# Scripted gesture tests, the same scripts as the macOS app's (label "gui": they open a window).
if(DIADRAW_BUILD_TESTS)
  # Every script in shell-tests/, so a new one needs no line here.
  file(GLOB shell_tests CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../shell-tests/*.script")
  list(TRANSFORM shell_tests REPLACE "^.*/([^/]+)\\.script$" "\\1")
  foreach(name IN LISTS shell_tests)
    add_test(NAME gtk_${name}
             COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/../shell-tests/run.sh" "$<TARGET_FILE:diadraw_gtk>" ${name})
    set_tests_properties(gtk_${name} PROPERTIES LABELS gui TIMEOUT 60
                         ENVIRONMENT "LSAN_OPTIONS=suppressions='${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp':print_suppressions=0")
  endforeach()
endif()
