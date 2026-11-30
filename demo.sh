#!/usr/bin/env bash
# End-to-end localhost test suite for the C++ gRPC FileTransfer system.
set -euo pipefail
cd "$(dirname "$0")"

PORT=50051
OUT_DIR=received
SERVER_LOG=/tmp/rpc_demo_server.log

rm -rf "$OUT_DIR" samples/big.bin samples/empty.txt "samples/hello world.txt"
mkdir -p samples

head -c 5242880 /dev/urandom > samples/big.bin
: > samples/empty.txt
cp samples/hello.txt "samples/hello world.txt"

./server "$PORT" "$OUT_DIR" > "$SERVER_LOG" 2>&1 &
SERVER_PID=$!
trap 'kill "$SERVER_PID" 2>/dev/null || true' EXIT
sleep 0.5

echo "=== TEST 1: Text file (hello.txt) ==="
./client "127.0.0.1:$PORT" samples/hello.txt

echo "=== TEST 2: 5 MB random binary file (big.bin) ==="
./client "127.0.0.1:$PORT" samples/big.bin

echo "=== TEST 3: Empty file (empty.txt) ==="
./client "127.0.0.1:$PORT" samples/empty.txt

echo "=== TEST 4: Filename with spaces (hello world.txt) ==="
./client "127.0.0.1:$PORT" "samples/hello world.txt"

echo "=== TEST 5: Path traversal sanitization (../../evil.txt) ==="
./client "127.0.0.1:$PORT" samples/hello.txt --name "../../evil.txt"

echo "=== TEST 6: Invalid filename rejection (..) ==="
if ./client "127.0.0.1:$PORT" samples/hello.txt --name ".."; then
  echo "ERROR: expected server rejection" >&2; exit 1
fi

echo "=== TEST 7: Malformed stream (chunk without metadata) ==="
./client "127.0.0.1:$PORT" --malformed

echo "=== TEST 8: Concurrent uploads (2 clients in parallel) ==="
./client "127.0.0.1:$PORT" samples/big.bin --name concurrent_a.bin &
PID_A=$!
./client "127.0.0.1:$PORT" samples/big.bin --name concurrent_b.bin &
PID_B=$!
wait "$PID_A" "$PID_B"

sleep 0.2
kill "$SERVER_PID" 2>/dev/null || true
wait "$SERVER_PID" 2>/dev/null || true

echo
echo "=== SERVER LOG ==="
cat "$SERVER_LOG"

echo
echo "=== INTEGRITY CHECK (cmp & sha256sum) ==="
cmp samples/hello.txt "$OUT_DIR/hello.txt"
cmp samples/big.bin "$OUT_DIR/big.bin"
cmp samples/empty.txt "$OUT_DIR/empty.txt"
cmp "samples/hello world.txt" "$OUT_DIR/hello world.txt"
cmp samples/hello.txt "$OUT_DIR/evil.txt"
cmp samples/big.bin "$OUT_DIR/concurrent_a.bin"
cmp samples/big.bin "$OUT_DIR/concurrent_b.bin"
sha256sum samples/hello.txt "$OUT_DIR/hello.txt" \
          samples/big.bin "$OUT_DIR/big.bin" \
          samples/empty.txt "$OUT_DIR/empty.txt" \
          "samples/hello world.txt" "$OUT_DIR/hello world.txt" \
          "$OUT_DIR/evil.txt" \
          "$OUT_DIR/concurrent_a.bin" "$OUT_DIR/concurrent_b.bin"
echo "ALL CHECKS PASSED"
