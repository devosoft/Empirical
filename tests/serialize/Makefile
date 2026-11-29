TEST_NAMES = SerialPod PortableState
TEST_DIR = $(CURDIR)

include ../Makefile-tests.mk

# Exact cross-host comparison, including every discrete Angle value. Optional Emscripten target.
.PHONY: test-portable-interop
test-portable-interop:
	mkdir -p temp
	$(CXX) $(FLAGS_main) -ffp-contract=off -fno-exceptions -O3 portable_interop.cpp -o temp/portable-native
	./temp/portable-native > temp/portable-native.txt
	$(CXX_web) $(FLAGS_main) -ffp-contract=off -fno-exceptions -O3 portable_interop.cpp -Wno-dollar-in-identifier-extension -sENVIRONMENT=node -sEXIT_RUNTIME=1 -o temp/portable-wasm.js
	node temp/portable-wasm.js > temp/portable-wasm.txt
	cmp temp/portable-native.txt temp/portable-wasm.txt
	cat temp/portable-native.txt
