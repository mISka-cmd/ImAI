cmake_minimum_required(VERSION 3.16)
project(SILT LANGUAGES CXX)
include(CTest)

set(IMGUI_DIR "" CACHE PATH "Path to a local Dear ImGui v1.91.9b checkout")
if(NOT EXISTS "${IMGUI_DIR}/imgui.h")
  message(FATAL_ERROR "Set IMGUI_DIR to the directory containing imgui.h from v1.91.9b")
endif()
file(STRINGS "${IMGUI_DIR}/imgui.h" IMGUI_TAG REGEX "^#define IMGUI_VERSION[ \t]+")
if(NOT IMGUI_TAG MATCHES "\"1\\.91\\.9b\"")
  message(FATAL_ERROR "This example targets Dear ImGui v1.91.9b. Found ${IMGUI_TAG}")
endif()

set(ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../imgui-craft/assets")
add_library(imgui_core STATIC
  "${IMGUI_DIR}/imgui.cpp"
  "${IMGUI_DIR}/imgui_draw.cpp"
  "${IMGUI_DIR}/imgui_widgets.cpp"
  "${IMGUI_DIR}/imgui_tables.cpp")
target_include_directories(imgui_core PUBLIC "${IMGUI_DIR}")
target_compile_features(imgui_core PUBLIC cxx_std_17)

if(BUILD_TESTING)
  add_executable(hud_checks src/hud_checks.cpp)
  target_include_directories(hud_checks PRIVATE "${ASSET_DIR}")
  target_link_libraries(hud_checks PRIVATE imgui_core)
  if(MSVC)
    target_compile_options(hud_checks PRIVATE /UNDEBUG /utf-8)
  else()
    target_compile_options(hud_checks PRIVATE -UNDEBUG)
  endif()
  add_test(NAME geometry_motion_budget COMMAND hud_checks)
endif()

if(WIN32)
  add_executable(SILT WIN32
    src/main.cpp
    "${IMGUI_DIR}/backends/imgui_impl_win32.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_dx11.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl2.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp")
  target_include_directories(SILT PRIVATE "${ASSET_DIR}" "${IMGUI_DIR}/backends")
  target_link_libraries(SILT PRIVATE imgui_core d3d11 dxgi d3dcompiler dwmapi gdi32 imm32 opengl32)
  if(MSVC)
    target_compile_options(SILT PRIVATE /utf-8)
  elseif(MINGW)
    target_link_options(SILT PRIVATE -static)
  endif()
  if(BUILD_TESTING)
    foreach(check IN ITEMS flow wake)
      set(run_dir "${CMAKE_CURRENT_BINARY_DIR}/checks/${check}")
      file(MAKE_DIRECTORY "${run_dir}/build")
      add_test(NAME silt_${check} COMMAND SILT --check --${check})
      set_tests_properties(silt_${check} PROPERTIES WORKING_DIRECTORY "${run_dir}" TIMEOUT 60)
    endforeach()
  endif()
else()
  message(STATUS "The SILT application requires Windows. The layout tests use ImGui core only.")
endif()
