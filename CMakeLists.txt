# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Piotr 'utak3r' Borys <piotr.borys@gmail.com>
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
cmake_minimum_required(VERSION 3.21)

project(LightLab VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets OpenGL OpenGLWidgets)

set(LIGHTLAB_SOURCES
    src/main.cpp
    src/app/RenderParams.h
    src/app/MainWindow.h
    src/app/MainWindow.cpp
    src/scene/Camera.h
    src/scene/Camera.cpp
    src/scene/SceneData.h
    src/scene/DemoScene.h
    src/scene/DemoScene.cpp
    src/renderer/GLViewport.h
    src/renderer/GLViewport.cpp
    src/renderer/ShaderManager.h
    src/renderer/ShaderManager.cpp
    src/renderer/RasterPass.h
    src/renderer/RasterPass.cpp
    src/renderer/RayTracePass.h
    src/renderer/RayTracePass.cpp
    src/renderer/CompositePass.h
    src/renderer/CompositePass.cpp
)

add_executable(LightLab ${LIGHTLAB_SOURCES})

target_include_directories(LightLab PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(LightLab PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
)

target_compile_definitions(LightLab PRIVATE
    $<$<CONFIG:Debug>:LIGHTLAB_SHADERS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders">
)

if(MSVC)
    target_compile_options(LightLab PRIVATE /W4 /permissive-)
else()
    target_compile_options(LightLab PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Copy shaders next to the executable for standalone runs while keeping source path for F5 hot-reload
add_custom_command(TARGET LightLab POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
        "$<TARGET_FILE_DIR:LightLab>/shaders"
    COMMENT "Copying shaders to output directory"
)

# --- Deploy target ---
set(PROJECT_DEPLOY_DIR "deploy" CACHE PATH "Output directory for the 'deploy' target (relative paths resolve against build dir)")
cmake_path(ABSOLUTE_PATH PROJECT_DEPLOY_DIR BASE_DIRECTORY "${CMAKE_BINARY_DIR}" NORMALIZE OUTPUT_VARIABLE _lightlab_deploy_dir)

set(_deploy_commands
    COMMAND ${CMAKE_COMMAND} -E make_directory "${_lightlab_deploy_dir}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:LightLab>" "${_lightlab_deploy_dir}/$<TARGET_FILE_NAME:LightLab>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/shaders" "${_lightlab_deploy_dir}/shaders"
)

if(WIN32)
    if(TARGET Qt6::qmake)
        get_target_property(_qt_qmake_exe Qt6::qmake IMPORTED_LOCATION)
        get_filename_component(_qt_bin_dir "${_qt_qmake_exe}" DIRECTORY)
    endif()
    find_program(WINDEPLOYQT_EXECUTABLE NAMES windeployqt6 windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXECUTABLE)
        list(APPEND _deploy_commands
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                $<$<CONFIG:Debug>:--debug>$<$<NOT:$<CONFIG:Debug>>:--release>
                --no-translations
                --dir "${_lightlab_deploy_dir}"
                "${_lightlab_deploy_dir}/$<TARGET_FILE_NAME:LightLab>"
        )
    else()
        message(WARNING "windeployqt not found; 'deploy' target will copy the binary and shaders without Qt runtime deployment.")
    endif()
endif()

add_custom_target(deploy
    DEPENDS LightLab
    ${_deploy_commands}
    COMMENT "Deploying LightLab to ${_lightlab_deploy_dir}"
    VERBATIM
)
