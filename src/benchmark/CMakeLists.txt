set(BENCHMARK_TARGET drawing_app_benchmark)

add_executable(${BENCHMARK_TARGET}
    main.cpp
    benchmark_runner.cpp
    gpu_timer.cpp
)

target_include_directories(${BENCHMARK_TARGET} PUBLIC ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(${BENCHMARK_TARGET}
    PRIVATE
        ${INFRASTRUCTURE_TARGET}
        SDL3::SDL3
        glad
        drawing_app_config
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${BENCHMARK_TARGET} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

# Debug from the output directory so relative shaders/ and assets/ paths resolve.
set_property(TARGET ${BENCHMARK_TARGET} PROPERTY
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${BENCHMARK_TARGET}>"
)

add_custom_command(TARGET ${BENCHMARK_TARGET} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/shaders
            $<TARGET_FILE_DIR:${BENCHMARK_TARGET}>/shaders
)

add_custom_command(TARGET ${BENCHMARK_TARGET} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:${BENCHMARK_TARGET}>/assets
)
