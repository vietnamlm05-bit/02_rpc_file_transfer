cmake_minimum_required(VERSION 3.16)
project(rpc_file_transfer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GRPC REQUIRED IMPORTED_TARGET grpc++)
pkg_check_modules(PROTOBUF REQUIRED IMPORTED_TARGET protobuf)
pkg_check_modules(OPENSSL REQUIRED IMPORTED_TARGET openssl)
find_package(Threads REQUIRED)

find_program(PROTOC protoc REQUIRED)
find_program(GRPC_CPP_PLUGIN grpc_cpp_plugin REQUIRED)

set(PROTO_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proto/filetransfer.proto")
set(GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GEN_DIR}")

set(PROTO_SRCS "${GEN_DIR}/filetransfer.pb.cc")
set(PROTO_HDRS "${GEN_DIR}/filetransfer.pb.h")
set(GRPC_SRCS  "${GEN_DIR}/filetransfer.grpc.pb.cc")
set(GRPC_HDRS  "${GEN_DIR}/filetransfer.grpc.pb.h")

add_custom_command(
    OUTPUT "${PROTO_SRCS}" "${PROTO_HDRS}" "${GRPC_SRCS}" "${GRPC_HDRS}"
    COMMAND "${PROTOC}"
        "--grpc_out=generated"
        "--cpp_out=generated"
        "-I" "${CMAKE_CURRENT_SOURCE_DIR}/proto"
        "--plugin=protoc-gen-grpc=${GRPC_CPP_PLUGIN}"
        "filetransfer.proto"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    DEPENDS "${PROTO_FILE}"
    VERBATIM
    COMMENT "Generating Protobuf and gRPC C++ stubs from filetransfer.proto"
)

add_library(filetransfer_proto STATIC
    "${PROTO_SRCS}"
    "${GRPC_SRCS}"
)
target_include_directories(filetransfer_proto PUBLIC "${GEN_DIR}")
target_link_libraries(filetransfer_proto PUBLIC
    PkgConfig::GRPC
    PkgConfig::PROTOBUF
    Threads::Threads
)

add_executable(server src/server.cpp)
target_include_directories(server PRIVATE src)
target_compile_options(server PRIVATE -Wall -Wextra)
target_link_libraries(server PRIVATE filetransfer_proto PkgConfig::OPENSSL)

add_executable(client src/client.cpp)
target_include_directories(client PRIVATE src)
target_compile_options(client PRIVATE -Wall -Wextra)
target_link_libraries(client PRIVATE filetransfer_proto PkgConfig::OPENSSL)
