CXX             := g++
CXXFLAGS        := -std=c++17 -O2 -Wall -Wextra
PROTOC          := protoc
GRPC_CPP_PLUGIN := $(shell which grpc_cpp_plugin)

PKG_CFLAGS := $(shell pkg-config --cflags grpc++ protobuf openssl)
PKG_LIBS   := $(shell pkg-config --libs grpc++ protobuf openssl) -lpthread

GEN_DIR    := generated
PROTO_DIR  := proto
PROTO_FILE := $(PROTO_DIR)/filetransfer.proto

PB_CC      := $(GEN_DIR)/filetransfer.pb.cc
PB_H       := $(GEN_DIR)/filetransfer.pb.h
GRPC_CC    := $(GEN_DIR)/filetransfer.grpc.pb.cc
GRPC_H     := $(GEN_DIR)/filetransfer.grpc.pb.h
GEN_OBJS   := $(GEN_DIR)/filetransfer.pb.o $(GEN_DIR)/filetransfer.grpc.pb.o

.PHONY: all proto clean

all: server client

proto: $(PB_CC) $(GRPC_CC)

$(PB_CC): $(PROTO_FILE)
	@mkdir -p $(GEN_DIR)
	$(PROTOC) -I $(PROTO_DIR) \
		--cpp_out=$(GEN_DIR) \
		--grpc_out=$(GEN_DIR) \
		--plugin=protoc-gen-grpc=$(GRPC_CPP_PLUGIN) \
		$(PROTO_FILE)

$(PB_H) $(GRPC_CC) $(GRPC_H): $(PB_CC)
	@test -f $@ || rm -f $(PB_CC)

$(GEN_DIR)/%.o: $(GEN_DIR)/%.cc
	$(CXX) -std=c++17 -O2 $(PKG_CFLAGS) -I$(GEN_DIR) -c $< -o $@

server: src/server.cpp src/common.hpp $(PB_H) $(GRPC_H) $(GEN_OBJS)
	$(CXX) $(CXXFLAGS) $(PKG_CFLAGS) -Isrc -I$(GEN_DIR) src/server.cpp $(GEN_OBJS) -o $@ $(PKG_LIBS)

client: src/client.cpp src/common.hpp $(PB_H) $(GRPC_H) $(GEN_OBJS)
	$(CXX) $(CXXFLAGS) $(PKG_CFLAGS) -Isrc -I$(GEN_DIR) src/client.cpp $(GEN_OBJS) -o $@ $(PKG_LIBS)

clean:
	rm -rf $(GEN_DIR) build server client
