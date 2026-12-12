cmake_minimum_required(VERSION 3.18)
project(gonome_core LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
find_package(Fcitx5Utils REQUIRED)
set(UK_SOURCE "" CACHE PATH "Pinned fcitx5-unikey checkout")
if(NOT EXISTS "${UK_SOURCE}/unikey/ukengine.cpp")
  message(FATAL_ERROR "Set UK_SOURCE to fcitx5-unikey checkout")
endif()
set(U "${UK_SOURCE}/unikey")
add_executable(gonome-core main.cpp
  ${U}/byteio.cpp ${U}/charset.cpp ${U}/convert.cpp ${U}/data.cpp
  ${U}/inputproc.cpp ${U}/mactab.cpp ${U}/pattern.cpp ${U}/ukengine.cpp)
target_include_directories(gonome-core PRIVATE "${U}")
target_link_libraries(gonome-core PRIVATE Fcitx5::Utils)
