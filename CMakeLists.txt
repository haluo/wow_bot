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

# 汇总纯场景对象，供一次链接多个场景的 C++ 宿主使用。
add_library(wow_scenes STATIC)
target_link_libraries(wow_scenes PUBLIC wow_vision)

enable_language(RC)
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

add_executable(wow_calibrate WIN32 src/calibrate/main.cpp src/calibrate/canvas.cpp
    src/calibrate/calibration.cpp src/calibrate/calibrate.rc)
target_link_libraries(wow_calibrate PRIVATE wow_vision comdlg32 comctl32 dwmapi shell32)
configure_window_cli(wow_calibrate)

add_library(wow_scene_cli STATIC src/cli/arguments.cpp src/cli/scene_commands.cpp)
target_link_libraries(wow_scene_cli PUBLIC wow_vision)

add_library(wow_detector_cli STATIC src/cli/detector_args.cpp)
target_link_libraries(wow_detector_cli PUBLIC wow_scene_cli)

add_executable(wow_detect src/detect_main.cpp)
configure_window_cli(wow_detect)

option(WOW_WITH_YOLO "通过 OpenCV DNN 启用 YOLO 离线检测" OFF)
if(WOW_WITH_YOLO)
    find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc dnn)
    add_library(wow_yolo STATIC src/vision/yolo_detector.cpp src/vision/reference_detector.cpp)
    target_include_directories(wow_yolo PUBLIC src/vision ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(wow_yolo PUBLIC wow_vision ${OpenCV_LIBS})
    target_link_libraries(wow_detector_cli PRIVATE wow_yolo)
    target_compile_definitions(wow_detector_cli PRIVATE WOW_WITH_YOLO=1)
    if(MINGW)
        if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
            target_link_libraries(wow_yolo PUBLIC stdc++fs)
        endif()
    endif()
endif()

# 场景实现只编译一次。场景命令负责组装依赖，综合入口和独立入口共用该命令。
function(add_scene name implementation cli_support)
    set(dir src/scenes/${name})
    add_library(wow_scene_${name} OBJECT ${dir}/${implementation}.cpp)
    target_link_libraries(wow_scene_${name} PUBLIC wow_vision)
    target_sources(wow_scenes PRIVATE $<TARGET_OBJECTS:wow_scene_${name}>)

    add_library(wow_${name}_command STATIC ${dir}/command.cpp)
    target_link_libraries(wow_${name}_command PRIVATE wow_scene_${name} PUBLIC ${cli_support})
    target_link_libraries(wow_detect PRIVATE wow_${name}_command)
endfunction()

function(add_scene_executable name)
    add_executable(wow_${name} src/scenes/${name}/main.cpp)
    target_link_libraries(wow_${name} PRIVATE wow_${name}_command)
    configure_window_cli(wow_${name})
endfunction()

add_scene(colors color_scene wow_scene_cli)
add_scene(mining mining_scene wow_detector_cli)
add_scene(detection detection_scene wow_detector_cli)
add_library(wow_minimap STATIC src/navigation/minimap.cpp)
target_link_libraries(wow_minimap PUBLIC wow_vision)
add_scene(navigation navigation_scene wow_scene_cli)
target_link_libraries(wow_scene_navigation PUBLIC wow_minimap)
target_link_libraries(wow_scenes PUBLIC wow_minimap)
target_link_libraries(wow_mining_command PRIVATE wow_navigation_command)
add_scene_executable(colors)
add_scene_executable(navigation)

if(WOW_WITH_YOLO)
    add_scene_executable(mining)
    add_scene_executable(detection)
    if(TARGET opencv_world)
        get_target_property(opencv_type opencv_world TYPE)
        if(opencv_type STREQUAL "SHARED_LIBRARY")
            # 各入口共用运行目录。生成时解析路径，独立构建时只复制一次 DLL。
            set(copy_script "${CMAKE_CURRENT_BINARY_DIR}/copy-opencv-$<CONFIG>.cmake")
            file(GENERATE OUTPUT "${copy_script}" CONTENT
                "file(COPY [[$<TARGET_FILE:opencv_world>]] DESTINATION [[$<TARGET_FILE_DIR:wow_detect>]])\n")
            add_custom_target(wow_opencv_runtime COMMAND ${CMAKE_COMMAND} -P "${copy_script}" VERBATIM)
            add_dependencies(wow_yolo wow_opencv_runtime)
        endif()
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(calibration_tests tests/calibration_tests.cpp src/calibrate/calibration.cpp)
    target_link_libraries(calibration_tests PRIVATE wow_vision)
    add_test(NAME calibration COMMAND calibration_tests)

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
    add_executable(navigation_tests tests/navigation_tests.cpp)
    target_link_libraries(navigation_tests PRIVATE wow_scenes)
    add_test(NAME minimap_navigation COMMAND navigation_tests)
    set(nav_samples "${CMAKE_CURRENT_SOURCE_DIR}/samples/navigation")
    set(turn "${nav_samples}/turn.bmp")
    set(aligned "${nav_samples}/aligned.bmp")
    set(closer "${nav_samples}/closer.bmp")
    set(near "${nav_samples}/near.bmp")
    add_test(NAME navigation_replay COMMAND wow_navigation --minimap 0 0 48 48 --player 24 24
             --tip 3 5 0 220 255 0 --ore 255 194 30 0
             ${turn} ${turn} ${turn}
             ${aligned} ${aligned} ${aligned} ${aligned} ${aligned} ${aligned} ${aligned}
             ${closer} ${closer} ${closer} ${closer} ${closer} ${near} ${near})
    set_tests_properties(navigation_replay PROPERTIES PASS_REGULAR_EXPRESSION "nav-arrived")
    add_executable(action_tests tests/action_tests.cpp)
    target_link_libraries(action_tests PRIVATE wow_scene_colors)
    add_test(NAME scene_keys_and_movement COMMAND action_tests)
    add_test(NAME standalone_colors COMMAND wow_colors --point 172 151 29 159 119 0
             --tap Skill1 "${CMAKE_CURRENT_SOURCE_DIR}/samples/thorium/small-thorium.bmp")
    set_tests_properties(standalone_colors PROPERTIES PASS_REGULAR_EXPRESSION "key-tap-request=Skill1 color-match")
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
        set(ore_sample "${CMAKE_CURRENT_SOURCE_DIR}/samples/thorium/small-thorium.bmp")
        add_test(NAME standalone_detection COMMAND wow_detection reference "${ore_sample}" 101 36 150 239 "${ore_sample}")
        set_tests_properties(standalone_detection PROPERTIES PASS_REGULAR_EXPRESSION "click-request")
        add_test(NAME standalone_mining COMMAND wow_mining reference "${ore_sample}" 101 36 150 239 "${ore_sample}" "${ore_sample}")
        set_tests_properties(standalone_mining PROPERTIES PASS_REGULAR_EXPRESSION "awaiting-mining-result")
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
