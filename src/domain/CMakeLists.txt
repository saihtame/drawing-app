add_library(${DOMAIN_TARGET} STATIC
    documents/document.cpp
    documents/canvas_layer.cpp
    tools/stroke_tool.cpp
    tools/brush_tool.cpp
)

target_include_directories(${DOMAIN_TARGET} PUBLIC ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(${DOMAIN_TARGET}
    PUBLIC
        drawing_app_config
        uuid_v4::uuid_v4
        glm::glm
)
