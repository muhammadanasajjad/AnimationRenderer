# Standalone build. From the project root:
#   cmake -S ui -B build-ui && cmake --build build-ui
cmake_minimum_required(VERSION 3.21)
project(AnimationEditor C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets)

# If these are not found, pass -DGLAD_INCLUDE=..., -DGLAD_SOURCE=... or -DGLM_INCLUDE=...
set(HINTS ${ROOT} ${ROOT}/include ${ROOT}/external ${ROOT}/external/glad/include
          ${ROOT}/external/glm ${ROOT}/vendor ${ROOT}/vendor/glad/include ${ROOT}/vendor/glm)
find_path(GLAD_INCLUDE glad/glad.h HINTS ${HINTS} REQUIRED)
find_path(GLM_INCLUDE glm/glm.hpp HINTS ${HINTS} REQUIRED)
find_file(GLAD_SOURCE glad.c HINTS ${ROOT} ${ROOT}/src ${ROOT}/external/glad/src
          ${ROOT}/vendor/glad/src ${GLAD_INCLUDE}/../src REQUIRED)

file(GLOB CORE ${ROOT}/language/*.cpp ${ROOT}/animation/*.cpp
               ${ROOT}/scene/*.cpp ${ROOT}/renderer/*.cpp)

add_executable(animation_editor
    ${ROOT}/main.cpp ${CORE} ${GLAD_SOURCE}
    MainWindow.cpp MainWindow.h
    PreviewWidget.cpp PreviewWidget.h
    TimelineWidget.h)
target_include_directories(animation_editor PRIVATE ${GLAD_INCLUDE} ${GLM_INCLUDE})
target_link_libraries(animation_editor PRIVATE Qt6::Widgets Qt6::OpenGLWidgets ${CMAKE_DL_LIBS})

add_custom_command(TARGET animation_editor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${ROOT}/shaders $<TARGET_FILE_DIR:animation_editor>/shaders)
