#include "common.hpp"
#include "filetransfer.grpc.pb.h"

#include <grpcpp/grpcpp.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

namespace fs = std::filesystem;
using namespace filetransfer;
using grpc::ServerBuilder;
using grpc::ServerContext;
using grpc::ServerReader;
using grpc::Status;
using grpc::StatusCode;

class FileTransferServiceImpl final : public FileTransfer::Service {
public:
    explicit FileTransferServiceImpl(fs::path out_dir) : out_dir_(std::move(out_dir)) {}

    Status Upload(ServerContext* context, ServerReader<UploadRequest>* reader,
                  UploadReply* reply) override {
        UploadRequest req;
        if (!reader->Read(&req) || req.payload_case() != UploadRequest::kMetadata) {
            return Status(StatusCode::INVALID_ARGUMENT,
                          "first message must contain file metadata");
        }
        const std::string name = app::safe_name(req.metadata().filename());
        const std::uint64_t expected = req.metadata().file_size();
        if (name.empty()) {
            return Status(StatusCode::INVALID_ARGUMENT, "bad filename");
        }

        const fs::path tmp =
            out_dir_ / (".upload." + std::to_string(next_id_.fetch_add(1)) + ".tmp");
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            return Status(StatusCode::INTERNAL, "cannot create destination file");
        }

        // Any failure removes the partial file, so the output dir only holds complete uploads.
        auto fail = [&](StatusCode code, const char* msg) {
            out.close();
            std::error_code ec;
            fs::remove(tmp, ec);
            return Status(code, msg);
        };

        try {
            app::Sha256 sha;
            std::uint64_t received = 0;
            while (reader->Read(&req)) {
                if (req.payload_case() != UploadRequest::kChunk) {
                    return fail(StatusCode::INVALID_ARGUMENT, "expected data chunk");
                }
                const auto& data = req.chunk();
                if (!out.write(data.data(), static_cast<std::streamsize>(data.size()))) {
                    return fail(StatusCode::INTERNAL, "disk write error");
                }
                sha.update(data.data(), data.size());
                received += data.size();
            }
            out.close();
            if (context->IsCancelled()) {
                return fail(StatusCode::CANCELLED, "upload cancelled");
            }
            if (received != expected) {
                return fail(StatusCode::DATA_LOSS, "size mismatch");
            }
            fs::rename(tmp, out_dir_ / name);

            reply->set_stored_name(name);
            reply->set_bytes_received(received);
            reply->set_sha256(sha.finalize());
            std::cout << "received " + name + " (" + std::to_string(received) + " bytes)\n"
                      << std::flush;
            return Status::OK;
        } catch (const std::exception& ex) {
            return fail(StatusCode::INTERNAL, ex.what());
        }
    }

private:
    fs::path out_dir_;
    std::atomic<std::uint64_t> next_id_{1};
};

int main(int argc, char** argv) {
    const std::string port = (argc > 1) ? argv[1] : "50051";
    const fs::path out_dir = (argc > 2) ? argv[2] : "received";
    fs::create_directories(out_dir);

    FileTransferServiceImpl service(out_dir);
    ServerBuilder builder;
    builder.AddListeningPort("0.0.0.0:" + port, grpc::InsecureServerCredentials());
    builder.RegisterService(&service);

    std::unique_ptr<grpc::Server> server(builder.BuildAndStart());
    if (!server) {
        std::cerr << "error: cannot listen on 0.0.0.0:" << port << "\n";
        return 1;
    }
    std::cout << "server listening on 0.0.0.0:" << port << ", saving to "
              << out_dir.string() << "/" << std::endl;
    server->Wait();
    return 0;
}
