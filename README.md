# Practical Work 2: RPC File Transfer (C++ / gRPC)

**Repository:** https://github.com/vietnamlm05-bit/02_rpc_file_transfer

Upgrade of Practical Work 1 (TCP socket file transfer) to a Remote Procedure Call (RPC) file transfer system written in **C++17** using **Protocol Buffers (proto3)** as the IDL and **gRPC** (`protoc` + `grpc_cpp_plugin`) as the RPC compiler.

## Project Structure

| Path | Role |
| :--- | :--- |
| `proto/filetransfer.proto` | Protobuf IDL defining `FileTransfer.Upload` client-streaming RPC |
| `src/common.hpp` | Shared helpers (`kChunkSize`, `safe_name`, OpenSSL `Sha256`) |
| `src/server.cpp` | gRPC server receiving streamed chunks, writing atomically, returning SHA-256 |
| `src/client.cpp` | gRPC client streaming a file in 64 KiB chunks and verifying the returned SHA-256 |
| `CMakeLists.txt` / `Makefile` | Runs `protoc` + `grpc_cpp_plugin` and builds `server` and `client` |
| `demo.sh` | Runs 8 localhost test cases (including concurrent uploads) and compares SHA-256 checksums |

## Prerequisites (Debian / Ubuntu / Parrot OS)

```bash
sudo apt-get update
sudo apt-get install -y build-essential pkg-config cmake \
    libgrpc++-dev protobuf-compiler-grpc protobuf-compiler libprotobuf-dev libssl-dev
```

## Build & Run

Using `make`:

```bash
make
./server 50051 received
./client 127.0.0.1:50051 samples/hello.txt
```

Or using `cmake`:

```bash
cmake -B build && cmake --build build
./build/server 50051 received
./build/client 127.0.0.1:50051 samples/hello.txt
```

Run the full test suite:

```bash
chmod +x demo.sh
./demo.sh
```
