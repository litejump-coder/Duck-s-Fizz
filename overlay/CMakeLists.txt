cmake_minimum_required(VERSION 3.22)

project(DucksFizzOverlay VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Embed the label font (Atkinson Hyperlegible Bold, SIL Open Font Licence) in the program.
set(FONT_FILE ${CMAKE_CURRENT_SOURCE_DIR}/assets/AtkinsonHyperlegible-Bold.ttf)
set(FONT_CPP ${CMAKE_CURRENT_BINARY_DIR}/FontData.cpp)
file(READ ${FONT_FILE} FONT_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," FONT_BYTES "${FONT_HEX}")
file(WRITE ${FONT_CPP} "namespace dfz { extern const unsigned char fontData[]; const unsigned char fontData[] = { ${FONT_BYTES} }; }\n")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${FONT_FILE})

set(SOURCES
    src/main.cpp
    src/Canvas.cpp
    src/Demo.cpp
    src/Draw.cpp
    src/Net.cpp
    src/Protocol.cpp
    src/Tracks.cpp
    ${FONT_CPP})

if (WIN32)
    # OpenVR SDK (BSD-3-Clause): just the header, import library and DLL, pinned to a release.
    set(OPENVR_TAG v2.15.6)
    set(OPENVR_URL https://raw.githubusercontent.com/ValveSoftware/openvr/${OPENVR_TAG})
    set(OPENVR_DIR ${CMAKE_CURRENT_BINARY_DIR}/openvr)
    foreach(item headers/openvr.h lib/win64/openvr_api.lib bin/win64/openvr_api.dll LICENSE)
        if (NOT EXISTS ${OPENVR_DIR}/${item})
            file(DOWNLOAD ${OPENVR_URL}/${item} ${OPENVR_DIR}/${item} STATUS st TLS_VERIFY ON)
            list(GET st 0 code)
            if (NOT code EQUAL 0)
                message(FATAL_ERROR "Could not download OpenVR ${item}: ${st}")
            endif()
        endif()
    endforeach()

    add_executable(DucksFizzOverlay WIN32 ${SOURCES}
        src/VrOverlay_win.cpp
        src/PreviewWindow_win.cpp
        src/app.rc)
    target_include_directories(DucksFizzOverlay PRIVATE ${OPENVR_DIR}/headers)
    target_link_libraries(DucksFizzOverlay PRIVATE
        ${OPENVR_DIR}/lib/win64/openvr_api.lib d3d11 dxgi ws2_32 winmm)
    target_compile_definitions(DucksFizzOverlay PRIVATE NOMINMAX UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
    add_custom_command(TARGET DucksFizzOverlay POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${OPENVR_DIR}/bin/win64/openvr_api.dll $<TARGET_FILE_DIR:DucksFizzOverlay>)
    if (MSVC)
        target_compile_options(DucksFizzOverlay PRIVATE /W3 /utf-8)
        set_property(TARGET DucksFizzOverlay PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
    endif()
else()
    # Other systems: no VR or window, used to test the drawing (--png).
    add_executable(DucksFizzOverlay ${SOURCES} src/Platform_stub.cpp)
    target_compile_options(DucksFizzOverlay PRIVATE -Wall -Wextra)
    find_package(Threads REQUIRED)
    target_link_libraries(DucksFizzOverlay PRIVATE Threads::Threads)
endif()

target_include_directories(DucksFizzOverlay PRIVATE src third_party/stb)
