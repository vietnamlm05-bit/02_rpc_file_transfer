#include "common.hpp"
#include "filetransfer.grpc.pb.h"

#include <grpcpp/grpcpp.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace filetransfer;
using grpc::ClientContext;
using grpc::Status;

namespace {

// Test case 7: send a chunk without the mandatory metadata header.
int run_malformed(FileTransfer::Stub& stub) {
    ClientContext context;
    UploadReply reply;
    auto writer = stub.Upload(&context, &reply);

    UploadRequest bad;
    bad.set_chunk("no metadata");
    writer->Write(bad);
    writer->WritesDone();

    const Status status = writer->Finish();
    std::cout << "server answered [code=" << status.error_code()
              << "]: " << status.error_message() << std::endl;
    return status.error_code() == grpc::StatusCode::INVALID_ARGUMENT ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "usage: " << argv[0]
                  << " <host:port> <file> [--name <remote_name>]\n"
                  << "       " << argv[0] << " <host:port> --malformed\n";
        return 1;
    }

    const std::string target = argv[1];
    auto stub = FileTransfer::NewStub(
        grpc::CreateChannel(target, grpc::InsecureChannelCredentials()));

    if (std::string(argv[2]) == "--malformed") {
        return run_malformed(*stub);
    }

    const fs::path local = argv[2];
    std::string remote_name = local.filename().string();
    if (argc == 5 && std::string(argv[3]) == "--name") {
        remote_name = argv[4];
    } else if (argc != 3) {
        std::cerr << "error: bad arguments\n";
        return 1;
    }

    std::error_code ec;
    if (!fs::is_regular_file(local, ec)) {
        std::cerr << "error: cannot read '" << local.string() << "'\n";
        return 1;
    }
    const std::uint64_t file_size = fs::file_size(local, ec);
    std::ifstream in(local, std::ios::binary);
    if (ec || !in) {
        std::cerr << "error: cannot open '" << local.string() << "'\n";
        return 1;
    }

    ClientContext context;
    UploadReply reply;
    auto writer = stub->Upload(&context, &reply);

    UploadRequest meta;
    meta.mutable_metadata()->set_filename(remote_name);
    meta.mutable_metadata()->set_file_size(file_size);

    app::Sha256 sha;
    std::vector<char> buffer(app::kChunkSize);
    if (writer->Write(meta)) {
        while (in.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) ||
               in.gcount() > 0) {
            const std::size_t n = static_cast<std::size_t>(in.gcount());
            UploadRequest chunk;
            chunk.set_chunk(buffer.data(), n);
            if (!writer->Write(chunk)) {
                break;
            }
            sha.update(buffer.data(), n);
        }
    }
    if (in.bad()) {
        std::cerr << "error: disk read failure on '" << local.string() << "'\n";
        return 1;
    }

    writer->WritesDone();
    const Status status = writer->Finish();
    if (!status.ok()) {
        std::cerr << "RPC failed [code=" << status.error_code()
                  << "]: " << status.error_message() << "\n";
        return 1;
    }
    if (reply.bytes_received() != file_size || reply.sha256() != sha.finalize()) {
        std::cerr << "transfer FAILED: integrity mismatch\n";
        return 1;
    }

    std::cout << "transfer OK: stored as '" << reply.stored_name() << "' ("
              << reply.bytes_received() << " bytes), SHA-256 matches ("
              << reply.sha256().substr(0, 16) << "...)" << std::endl;
    return 0;
}
