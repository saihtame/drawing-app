add_library(${PRESENTATION_TARGET} STATIC
    editor_runtime.cpp
    ui.cpp
    menu_bar.cpp
    layers_panel.cpp
    canvas_panels/canvas_panel.cpp
    canvas_panels/canvas_panel_service.cpp
    popups/popup_manager.cpp
    popups/new_file_popup.cpp
    toolbar/toolbar_panel.cpp
    input/input_manager.cpp
)

target_include_directories(${PRESENTATION_TARGET} PUBLIC ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(${PRESENTATION_TARGET}
    PRIVATE
        glad
        stb::image
        nfd
    PUBLIC
        ${APPLICATION_TARGET}
        drawing_app_config
        # Public headers (editor_runtime.hpp, ui.hpp, canvas_panel.hpp,
        # input_manager.hpp) include SDL3 and ImGui headers, so consumers of
        # this library need their include directories too.
        SDL3::SDL3
        imgui
)

