cmake_minimum_required(VERSION 3.22.1)
project("lacmod")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
set(DOBBY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dobby")

# Build Dobby
if(EXISTS "${DOBBY_DIR}/CMakeLists.txt")
    set(DOBBY_DEBUG OFF CACHE BOOL "" FORCE)
    set(DOBBY_GENERATE_SHARED OFF CACHE BOOL "" FORCE)
    add_subdirectory("${DOBBY_DIR}" dobby_build)
endif()

# ImGui sources (OpenGL ES 3 + Android)
set(IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_android.cpp"
)

add_library(
    lacmod
    SHARED
    main.cpp
    ${IMGUI_SOURCES}
)

target_include_directories(
    lacmod
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
    "${DOBBY_DIR}/include"
)

find_library(log-lib log)

target_link_libraries(
    lacmod
    ${log-lib}
    GLESv3
    EGL
    dobby
)
