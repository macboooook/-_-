cmake_minimum_required(VERSION 3.16)
project(WiimoteAirMouse CXX)

if(NOT WIN32)
    message(FATAL_ERROR "WiimoteAirMouse is a Windows-only project.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Single self-contained .exe: static CRT, Unicode, no manifest dependency on the
# VC++ runtime.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/EHsc /W3 /utf-8 /DUNICODE /D_UNICODE)
endif()

# rc.exe resolves the .ico relative to the working directory; give it a stable path.
if(MSVC)
    set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} /i\"${CMAKE_CURRENT_SOURCE_DIR}/res\"")
endif()

add_executable(WiimoteAirMouse WIN32
    src/main.cpp
    src/wiimote.cpp
    res/app.rc
)

target_link_libraries(WiimoteAirMouse PRIVATE
    bthprops
    hid
    setupapi
    user32
    gdi32
    gdiplus
    shell32
    ole32
    advapi32
)

set_target_properties(WiimoteAirMouse PROPERTIES
    OUTPUT_NAME "WiimoteAirMouse"
    VS_DPI_AWARE "PerMonitor"
)

# The guide photos live next to the exe; copy them if present.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
    add_custom_command(TARGET WiimoteAirMouse POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/assets"
                "$<TARGET_FILE_DIR:WiimoteAirMouse>/assets")
endif()
