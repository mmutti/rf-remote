# Build, flash and test the RF Remote firmware.
# BOARD=plus2 (default): M5StickC Plus2, on /dev/ttyACM0.
# BOARD=plus: original M5StickC Plus, on /dev/ttyUSB0 (No OTA partitions: 2 MB app, 1.9 MB data).

BOARD ?= plus2

ifeq ($(BOARD),plus2)
FQBN := esp32:esp32:m5stack_stickc_plus2
PORT ?= /dev/ttyACM0
BAUD ?= 921600
else ifeq ($(BOARD),plus)
FQBN := esp32:esp32:m5stack_stickc_plus:PartitionScheme=no_ota
PORT ?= /dev/ttyUSB0
# Its USB bridge (CH552 as FT232) drops out at 921600 baud.
BAUD ?= 750000
else
$(error BOARD must be plus2 or plus)
endif

BUILD_DIR := build/fw-$(BOARD)
DATA_DIR ?= $(HOME)/rf-remote-data

TEST_SOURCES := $(wildcard tests/*.cpp) $(wildcard src/signal/*.cpp) $(wildcard src/input/*.cpp) $(wildcard src/audio/*.cpp) $(wildcard src/learn/*.cpp)
TEST_HEADERS := $(wildcard tests/*.h) $(wildcard src/signal/*.h) $(wildcard src/input/*.h) $(wildcard src/audio/*.h) $(wildcard src/learn/*.h)

.PHONY: test test-data compile upload monitor backup-data restore-data clean

test: build/tests
	./build/tests

build/tests: $(TEST_SOURCES) $(TEST_HEADERS)
	@mkdir -p build
	g++ -std=c++17 -Wall -Wextra -Werror -Isrc -o $@ $(TEST_SOURCES)

compile:
	arduino-cli compile --fqbn $(FQBN) --build-path $(BUILD_DIR) .

upload: compile
	arduino-cli upload --fqbn $(FQBN) -p $(PORT) --input-dir $(BUILD_DIR) .

monitor:
	arduino-cli monitor -p $(PORT) -c baudrate=115200

# Code files and sounds file: remote <-> $(DATA_DIR)/files (see tools/data-partition.sh).
backup-data restore-data:
	BOARD='$(BOARD)' FQBN='$(FQBN)' PORT='$(PORT)' BAUD='$(BAUD)' DATA_DIR='$(DATA_DIR)' tools/data-partition.sh $(@:-data=)

test-data:
	tests/test_data_partition.sh

clean:
	rm -rf build
