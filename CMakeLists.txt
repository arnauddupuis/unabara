cmake_minimum_required(VERSION 3.16)

# Set a default version in case VERSION file doesn't exist
set(UNABARA_VERSION "0.1")

# Try to read version from VERSION file
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.md")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.md" UNABARA_VERSION)
    string(STRIP "${UNABARA_VERSION}" UNABARA_VERSION)
    message(STATUS "Building Unabara version: ${UNABARA_VERSION}")
else()
    message(STATUS "VERSION file not found, using default version: ${UNABARA_VERSION}")
endif()


project(Unabara LANGUAGES CXX)


set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Quick Qml QuickControls2 Xml Multimedia DBus Concurrent Widgets Network)

# Configure a version header file
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/templates/version.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/include/version.h"
    @ONLY
)

set(PROJECT_SOURCES
    src/main.cpp
    src/core/dive_data.cpp
    src/core/log_parser.cpp
    src/core/format_parsers/parse_utils.cpp
    src/core/format_parsers/subsurface_parser.cpp
    src/core/format_parsers/uddf_parser.cpp
    src/core/format_parsers/fit_decoder.cpp
    src/core/format_parsers/fit_parser.cpp
    src/core/config.cpp
    src/core/units.cpp
    src/core/ffmpeg_probe.cpp
    src/core/ffmpeg_info.cpp
    src/core/video_probe.cpp
    src/core/video_clip.cpp
    src/core/clip_list_model.cpp
    src/core/clip_thumbnail.cpp
    src/core/color_grade.cpp
    src/core/cube_lut.cpp
    src/core/color_grade_export.cpp
    src/core/cell_data.cpp
    src/core/overlay_template.cpp
    src/ui/main_window.cpp
    src/ui/timeline.cpp
    src/ui/color_grade_controller.cpp
    src/ui/cell_model.cpp
    src/generators/overlay_gen.cpp
    src/generators/template_undo_stack.cpp
    src/generators/overlay_image_provider.cpp
    src/generators/lut_strip_image_provider.cpp
    src/generators/clip_thumb_image_provider.cpp
    src/generators/profile_renderer.cpp
    src/generators/profile_gen.cpp
    src/generators/profile_image_provider.cpp
    src/generators/frame_cache.cpp
    src/export/export_math.cpp
    src/export/ffmpeg_args.cpp
    src/export/frame_compositor.cpp
    src/export/image_export.cpp
    src/core/update_checker.cpp
    src/core/whatsnew.cpp
    src/core/recent_dives.cpp
    src/export/video_export.cpp
    resources.qrc
)

set(PROJECT_HEADERS
    include/core/dive_data.h
    include/core/log_parser.h
    include/core/format_parsers/idive_log_format_parser.h
    include/core/format_parsers/parse_utils.h
    include/core/format_parsers/subsurface_parser.h
    include/core/format_parsers/uddf_parser.h
    include/core/format_parsers/fit_decoder.h
    include/core/format_parsers/fit_parser.h
    include/core/config.h
    include/core/units.h
    include/core/ffmpeg_probe.h
    include/core/ffmpeg_info.h
    include/core/video_probe.h
    include/core/video_clip.h
    include/core/clip_list_model.h
    include/core/clip_thumbnail.h
    include/core/cell_data.h
    include/core/overlay_template.h
    include/core/video_overlay_layout.h
    include/ui/main_window.h
    include/ui/timeline.h
    include/ui/color_grade_controller.h
    include/ui/cell_model.h
    include/generators/overlay_gen.h
    include/generators/template_undo_stack.h
    include/generators/overlay_image_provider.h
    include/generators/lut_strip_image_provider.h
    include/generators/clip_thumb_image_provider.h
    include/generators/i_frame_generator.h
    include/generators/profile_renderer.h
    include/generators/profile_gen.h
    include/generators/profile_image_provider.h
    include/generators/frame_cache.h
    include/export/export_math.h
    include/export/frame_compositor.h
    include/export/image_export.h
    include/core/update_checker.h
    include/core/whatsnew.h
    include/export/video_export.h
    "${CMAKE_CURRENT_BINARY_DIR}/include/version.h"
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

qt_add_executable(unabara
    ${PROJECT_SOURCES}
    ${PROJECT_HEADERS}
)

if(APPLE)
    set(MACOSX_BUNDLE_ICON_FILE unabara.icns)
    set(APP_ICON_MACOS ${CMAKE_CURRENT_SOURCE_DIR}/resources/images/unabara.icns)
    set_source_files_properties(${APP_ICON_MACOS} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    target_sources(unabara PRIVATE ${APP_ICON_MACOS})
    set_target_properties(unabara PROPERTIES MACOSX_BUNDLE TRUE)
endif()

if(WIN32)
    target_sources(unabara PRIVATE resources/unabara.rc)
endif()

target_include_directories(unabara PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}/include
)

target_link_libraries(unabara PRIVATE
    Qt::Core
    Qt::Gui
    Qt::Quick
    Qt::Qml
    Qt::QuickControls2
    Qt::Xml
    Qt::Concurrent
    Qt::Widgets
    Qt::Multimedia
    Qt::DBus
    Qt::Network
)

install(TARGETS unabara
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Linux desktop integration (Flatpak, system installs)
if(UNIX AND NOT APPLE)
    install(FILES resources/org.unabara.unabara.desktop
        DESTINATION share/applications)
    install(FILES resources/org.unabara.unabara.metainfo.xml
        DESTINATION share/metainfo)
    install(FILES resources/images/unabara-icon.svg
        DESTINATION share/icons/hicolor/scalable/apps
        RENAME org.unabara.unabara.svg)
endif()

# Developer tools (headless template renderer used when authoring bundled
# templates) — not part of user builds or release artifacts. Also built with
# the tests: the golden-render regression test drives render_utp.
option(UNABARA_BUILD_TOOLS "Build developer tools" OFF)
option(UNABARA_BUILD_TESTS "Build the unit tests" OFF)
if(UNABARA_BUILD_TOOLS OR UNABARA_BUILD_TESTS)
    qt_add_executable(render_utp
        tools/render_utp/main.cpp
        src/core/dive_data.cpp
        src/core/config.cpp
        src/core/units.cpp
        src/core/cell_data.cpp
        src/core/overlay_template.cpp
        src/generators/overlay_gen.cpp
        include/core/dive_data.h
        include/core/config.h
        include/core/units.h
        include/generators/overlay_gen.h
        resources.qrc
    )
    target_include_directories(render_utp PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_BINARY_DIR}/include
    )
    target_link_libraries(render_utp PRIVATE Qt::Core Qt::Gui)
endif()

if(UNABARA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
