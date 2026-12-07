# Build, flash and test the RF Remote firmware.

FQBN := esp32:esp32:m5stack_stickc_plus2
PORT ?= /dev/ttyACM0

TEST_SOURCES := $(wildcard tests/*.cpp) $(wildcard src/signal/*.cpp) $(wildcard src/input/*.cpp) $(wildcard src/audio/*.cpp) $(wildcard src/learn/*.cpp)
TEST_HEADERS := $(wildcard tests/*.h) $(wildcard src/signal/*.h) $(wildcard src/input/*.h) $(wildcard src/audio/*.h) $(wildcard src/learn/*.h)

.PHONY: test compile upload monitor clean

test: build/tests
	./build/tests

build/tests: $(TEST_SOURCES) $(TEST_HEADERS)
	@mkdir -p build
	g++ -std=c++17 -Wall -Wextra -Werror -Isrc -o $@ $(TEST_SOURCES)

compile:
	arduino-cli compile --fqbn $(FQBN) --build-path build/fw .

upload: compile
	arduino-cli upload --fqbn $(FQBN) -p $(PORT) --input-dir build/fw .

monitor:
	arduino-cli monitor -p $(PORT) -c baudrate=115200

clean:
	rm -rf build
