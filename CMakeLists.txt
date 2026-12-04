cmake_minimum_required(VERSION 3.16)
project(wow_vision LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "截图后端需要 Windows")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
endif()

add_library(wow_vision STATIC
    src/frame.cpp src/capture.cpp src/match_points.cpp src/controller.cpp src/target_selector.cpp
    src/runtime/scene_runner.cpp src/runtime/frame_source.cpp src/runtime/action_executor.cpp
    src/runtime/key_bindings.cpp src/runtime/window_actions.cpp)
target_include_directories(wow_vision PUBLIC src)
target_compile_definitions(wow_vision PRIVATE _WIN32_WINNT=0x0601)
target_link_libraries(wow_vision PRIVATE gdi32 user32)

add_library(wow_scenes STATIC
    src/scenes/detection_scene.cpp src/scenes/mining/mining_scene.cpp src/scenes/color_scene.cpp)
target_link_libraries(wow_scenes PUBLIC wow_vision)

if(MINGW)
    enable_language(RC)
endif()
function(configure_window_cli target)
    if(MINGW)
        target_sources(${target} PRIVATE src/dpi.rc)
        target_link_options(${target} PRIVATE -municode)
    elseif(MSVC)
        target_sources(${target} PRIVATE src/dpi.manifest)
    endif()
endfunction()

add_executable(wow_probe src/main.cpp)
target_link_libraries(wow_probe PRIVATE wow_vision)
configure_window_cli(wow_probe)

add_executable(wow_detect src/detect_main.cpp src/cli/scene_commands.cpp)
target_link_libraries(wow_detect PRIVATE wow_scenes)
configure_window_cli(wow_detect)

option(WOW_WITH_YOLO "通过 OpenCV DNN 启用 YOLO 离线检测" OFF)
if(WOW_WITH_YOLO)
    find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc dnn)
    add_library(wow_yolo STATIC src/yolo_detector.cpp src/reference_detector.cpp)
    target_include_directories(wow_yolo PUBLIC ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(wow_yolo PUBLIC wow_vision ${OpenCV_LIBS})
    target_link_libraries(wow_detect PRIVATE wow_yolo)
    target_compile_definitions(wow_detect PRIVATE WOW_WITH_YOLO=1)
    if(TARGET opencv_world)
        get_target_property(opencv_world_type opencv_world TYPE)
        if(opencv_world_type STREQUAL "SHARED_LIBRARY")
            add_custom_command(TARGET wow_detect POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:opencv_world>" "$<TARGET_FILE_DIR:wow_detect>" VERBATIM)
        endif()
    endif()
    if(MINGW)
        if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
            target_link_libraries(wow_yolo PUBLIC stdc++fs)
        endif()
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(vision_tests tests/vision_tests.cpp)
    target_link_libraries(vision_tests PRIVATE wow_vision)
    add_test(NAME frame_and_bmp COMMAND vision_tests)

    add_executable(match_points_tests tests/match_points_tests.cpp)
    target_link_libraries(match_points_tests PRIVATE wow_vision)
    add_test(NAME match_points COMMAND match_points_tests)

    add_executable(find_points_tests tests/find_points_tests.cpp)
    target_link_libraries(find_points_tests PRIVATE wow_vision)
    add_test(NAME find_points COMMAND find_points_tests)

    add_executable(controller_tests tests/controller_tests.cpp)
    target_link_libraries(controller_tests PRIVATE wow_vision)
    add_test(NAME controller COMMAND controller_tests)

    add_executable(scene_tests tests/scene_tests.cpp)
    target_link_libraries(scene_tests PRIVATE wow_scenes)
    add_test(NAME scene_runtime_and_mining COMMAND scene_tests)
    add_executable(action_tests tests/action_tests.cpp)
    target_link_libraries(action_tests PRIVATE wow_scenes)
    add_test(NAME scene_keys_and_movement COMMAND action_tests)
    add_test(NAME colors_without_detector COMMAND wow_detect colors
             --point 172 151 29 159 119 0 --point 150 100 32 170 135 0
             "${CMAKE_CURRENT_SOURCE_DIR}/samples/thorium/small-thorium.bmp")
    set_tests_properties(colors_without_detector PROPERTIES
        PASS_REGULAR_EXPRESSION "selected=\\(172,151\\) color-match"
        FAIL_REGULAR_EXPRESSION "click-request")

    add_executable(target_selector_tests tests/target_selector_tests.cpp)
    target_link_libraries(target_selector_tests PRIVATE wow_vision)
    add_test(NAME target_selector COMMAND target_selector_tests)

    if(WOW_WITH_YOLO)
        add_executable(detector_tests tests/detector_tests.cpp)
        target_link_libraries(detector_tests PRIVATE wow_yolo)
        add_test(NAME detectors COMMAND detector_tests)
        set_tests_properties(detectors PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME thorium_reference COMMAND wow_detect reference samples/thorium/small-thorium.bmp
                 101 36 150 239 samples/thorium/small-thorium.bmp)
        set_tests_properties(thorium_reference PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            PASS_REGULAR_EXPRESSION "selected=\\(176,155\\) click-request")

        add_test(NAME thorium_mining COMMAND wow_detect mining reference samples/thorium/small-thorium.bmp
                 101 36 150 239 samples/thorium/small-thorium.bmp samples/thorium/small-thorium.bmp)
        set_tests_properties(thorium_mining PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            PASS_REGULAR_EXPRESSION "frame=2 candidates=1 selected=\\(176,155\\) awaiting-mining-result")
    endif()
endif()
