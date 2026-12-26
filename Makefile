CXX      ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wshadow
SRC      := src/crypto.cpp src/registry.cpp
HDR      := $(wildcard include/vax/*.hpp)

# Some macOS command line tool installs ship incomplete C++ headers; use the SDK's copy.
ifeq ($(shell uname -s),Darwin)
CXXFLAGS += -isystem $(shell xcrun --show-sdk-path)/usr/include/c++/v1
endif

all: build/vaccine

build/vaccine: $(SRC) $(HDR) cli/main.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -Iinclude $(SRC) cli/main.cpp -o $@

test: $(SRC) $(HDR) tests/test_main.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -O1 -g -fsanitize=address,undefined -Iinclude $(SRC) tests/test_main.cpp -o build/tests
	./build/tests

wasm: $(SRC) $(HDR) wasm/bindings.cpp
	@mkdir -p site
	cp web/* site/
	em++ -std=c++17 -O2 -fexceptions -lembind -Iinclude $(SRC) wasm/bindings.cpp -o site/vax.js \
	  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH=1

serve: wasm
	python3 -m http.server 8011 --directory site

clean:
	rm -rf build site

.PHONY: all test wasm serve clean
