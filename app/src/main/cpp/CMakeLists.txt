cmake_minimum_required(VERSION 3.10...4.5)
project("lacmod")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

set(IMGUI_LOCAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
if(EXISTS "${IMGUI_LOCAL_DIR}/imgui.cpp")
    set(IMGUI_DIR "${IMGUI_LOCAL_DIR}")
else()
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG master
    )
    FetchContent_MakeAvailable(imgui)
    set(IMGUI_DIR "${imgui_SOURCE_DIR}")
endif()

set(DOBBY_LOCAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dobby")
if(EXISTS "${DOBBY_LOCAL_DIR}/CMakeLists.txt")
    set(DOBBY_DEBUG OFF CACHE BOOL "" FORCE)
    set(DOBBY_GENERATE_SHARED OFF CACHE BOOL "" FORCE)
    add_subdirectory("${DOBBY_LOCAL_DIR}" dobby_build)
    set(DOBBY_TARGET dobby)
else()
    set(DOBBY_DEBUG OFF CACHE BOOL "" FORCE)
    set(DOBBY_GENERATE_SHARED OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        dobby
        GIT_REPOSITORY https://github.com/jmpews/Dobby.git
        GIT_TAG master
    )
    FetchContent_MakeAvailable(dobby)
    set(DOBBY_TARGET dobby)
endif()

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
    ${DOBBY_TARGET}
)
