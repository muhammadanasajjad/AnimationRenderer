cmake_minimum_required(VERSION 3.20)

project(AnimationRasteriser LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Widgets
    OpenGL
    OpenGLWidgets
)

find_package(OpenGL REQUIRED)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/*.cpp"
)

if(EXISTS "${CMAKE_SOURCE_DIR}/src/ui/TimelineWidget.h")
    list(APPEND SOURCES "${CMAKE_SOURCE_DIR}/src/ui/TimelineWidget.h")
endif()

add_executable(AnimationRasteriser
    ${SOURCES}
    external/glad/src/glad.c
)

target_include_directories(AnimationRasteriser PRIVATE
    external/glad/include
    include
)

target_link_libraries(AnimationRasteriser PRIVATE
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
    OpenGL::GL
)

add_custom_command(TARGET AnimationRasteriser POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:AnimationRasteriser>/shaders
)
