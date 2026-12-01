cmake_minimum_required(VERSION 3.16)
project(OpenGLApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 REQUIRED)

add_executable(OpenGLApp
        main.cpp
        Camera.cpp
        Mesh.cpp
        Model3D.cpp
        Shader.cpp
        stb_image.cpp
        tiny_obj_loader.cpp
        Window.cpp
        SkyBox.cpp
)

target_include_directories(OpenGLApp PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(OpenGLApp PRIVATE
        OpenGL::GL
        GLEW::GLEW
        glfw
)