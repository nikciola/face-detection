cmake_minimum_required(VERSION 3.16)
project(face_detection LANGUAGES CXX)

find_package(OpenCV 4.8 REQUIRED COMPONENTS core imgproc objdetect dnn highgui videoio)
add_executable(face_detection src/main.cpp)
target_compile_features(face_detection PRIVATE cxx_std_17)
target_include_directories(face_detection PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(face_detection PRIVATE ${OpenCV_LIBS})

set(model_path "${CMAKE_BINARY_DIR}/face_detection_yunet_2023mar.onnx")
file(DOWNLOAD
    "https://huggingface.co/opencv/face_detection_yunet/resolve/main/face_detection_yunet_2023mar.onnx"
    "${model_path}"
    EXPECTED_HASH SHA256=8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4
    TLS_VERIFY ON TIMEOUT 90)
target_compile_definitions(face_detection PRIVATE DEFAULT_MODEL_PATH="${model_path}")
