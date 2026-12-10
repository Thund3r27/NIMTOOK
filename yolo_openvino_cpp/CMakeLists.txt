cmake_minimum_required(VERSION 3.15)
project(yolo_openvino_cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Jesli OpenVINO jest zainstalowany przez pip, wskaz katalog cmake:
#   -DOpenVINO_DIR=$(python3 -c "import openvino,os;print(os.path.join(os.path.dirname(openvino.__file__),'cmake'))")
find_package(OpenVINO REQUIRED COMPONENTS Runtime)
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs dnn)

add_executable(yolo_ov
  src/main.cpp
  src/yolo_detector.cpp)
target_include_directories(yolo_ov PRIVATE src)
target_link_libraries(yolo_ov PRIVATE openvino::runtime ${OpenCV_LIBS})
target_compile_options(yolo_ov PRIVATE -Wall -Wextra)
