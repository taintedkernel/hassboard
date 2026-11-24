ifeq ($(origin TARGET),undefined)
TARGET_ARCH := $(firstword $(subst -, ,$(shell $(CXX) -dumpmachine)))
ifneq ($(filter x86_64 amd64 i386 i486 i586 i686,$(TARGET_ARCH)),)
TARGET = sim
else ifneq ($(filter arm% aarch64,$(TARGET_ARCH)),)
TARGET = rpi
else
$(error Cannot detect interface for architecture '$(TARGET_ARCH)'; set TARGET=sim or TARGET=rpi)
endif
endif
RGB_MATRIX_DIR ?= $(HOME)/rpi-rgb-led-matrix

MAGICK_CFLAGS ?= $(shell GraphicsMagick++-config --cppflags --cxxflags)
LIBPNG_CFLAGS ?= $(shell libpng-config --cflags)
MAGICK_LDFLAGS ?= $(shell GraphicsMagick++-config --ldflags --libs)
LIBPNG_LDFLAGS ?= $(shell libpng-config --ldflags --libs)

CXXFLAGS ?= -O3 -std=c++20 -W -Wall -Wextra -Wno-unused-parameter -g
CPPFLAGS += -D_FILE_OFFSET_BITS=64 -I./include
LDLIBS += -lpthread -lrt -lm -lmosquitto $(LIBPNG_LDFLAGS) $(MAGICK_LDFLAGS)

SOURCES = smartgirder.cpp widget.cpp display.cpp dashboard.cpp mqtt.cpp logger.cpp secrets.cpp datetime.cpp dynamicwidget.cpp widgetmanager.cpp font.cpp weather.cpp

ifeq ($(TARGET),sim)
WX_CFLAGS ?= $(shell wx-config --cxxflags)
WX_LDFLAGS ?= $(shell wx-config --libs)
CPPFLAGS += -D_SIMULATE -I../rpi-rgb-led-matrix/include $(WX_CFLAGS)
LDLIBS += $(WX_LDFLAGS)
SOURCES += simulation.cpp simulationmqtt.cpp matrix.cpp bdf-font.cpp
else ifeq ($(TARGET),rpi)
CPPFLAGS += -I$(RGB_MATRIX_DIR)/include
LDFLAGS += -L$(RGB_MATRIX_DIR)/lib
LDLIBS += -lrgbmatrix
else
$(error Unsupported TARGET '$(TARGET)'; use sim or rpi)
endif

BUILD_DIR = ../build/$(TARGET)
OBJECTS = $(SOURCES:%.cpp=$(BUILD_DIR)/%.o)
BINARY = $(BUILD_DIR)/smartgirder

.PHONY: all build check clean nokill smartgirder sim rpi test-animation test-mqtt test-widget test-logger test-simulation-mqtt test-matrix-cache test-matrix-cache-native ../smartgirder

all: STOP_RUNNING = 1
all: build

build: ../smartgirder

check:
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fsyntax-only $(SOURCES)

ANIMATION_TEST = ../build/tests/animation_test
MQTT_TEST = ../build/tests/mqtt_test
WIDGET_TEST = ../build/tests/widget_test
LOGGER_TEST = ../build/tests/logger_test
LOGGER_FILE_TEST = ../build/tests/logger_file_test
SIMULATION_MQTT_TEST = ../build/tests/simulationmqtt_test
MATRIX_CACHE_TEST = ../build/tests/matrixcache_test
MATRIX_CACHE_NATIVE_TEST = ../build/tests/matrixcache_native_test
SANITIZER_TEST_FLAGS = -std=c++20 -O1 -g -Wall -Wextra -Wno-unused-parameter -fno-omit-frame-pointer -fsanitize=address,undefined

test-animation: $(ANIMATION_TEST)
	ASAN_OPTIONS=detect_leaks=1 ./$(ANIMATION_TEST)

$(ANIMATION_TEST): ../tests/animation_test.cpp dynamicwidget.cpp weather.cpp $(wildcard include/*.h)
	@mkdir -p $(@D)
	$(CXX) -D_SIMULATE -I./include -I../rpi-rgb-led-matrix/include $(LIBPNG_CFLAGS) $(SANITIZER_TEST_FLAGS) ../tests/animation_test.cpp dynamicwidget.cpp weather.cpp -o $@ $(LIBPNG_LDFLAGS)

test-mqtt: $(MQTT_TEST)
	ASAN_OPTIONS=detect_leaks=1 ./$(MQTT_TEST)

$(MQTT_TEST): ../tests/mqtt_test.cpp mqtt.cpp include/mqtt.h include/logger.h
	@mkdir -p $(@D)
	$(CXX) -I./include $(SANITIZER_TEST_FLAGS) ../tests/mqtt_test.cpp mqtt.cpp -lmosquitto -o $@

test-widget: $(WIDGET_TEST)
	ASAN_OPTIONS=detect_leaks=1 ./$(WIDGET_TEST)

$(WIDGET_TEST): ../tests/widget_test.cpp widget.cpp font.cpp logger.cpp datetime.cpp $(wildcard include/*.h)
	@mkdir -p $(@D)
	$(CXX) -I./include -I../rpi-rgb-led-matrix/include $(LIBPNG_CFLAGS) $(SANITIZER_TEST_FLAGS) -fno-sanitize=vptr ../tests/widget_test.cpp widget.cpp font.cpp logger.cpp datetime.cpp -o $@ $(LIBPNG_LDFLAGS)

test-logger: $(LOGGER_TEST) $(LOGGER_FILE_TEST)
	ASAN_OPTIONS=detect_leaks=1 ./$(LOGGER_TEST)
	ASAN_OPTIONS=detect_leaks=1 ./$(LOGGER_FILE_TEST)

$(LOGGER_FILE_TEST): TEST_LOG_FLAGS = -DLOG_TO_FILE=true -DLOG_PATH='"/dev/null"'

$(LOGGER_TEST) $(LOGGER_FILE_TEST): ../tests/logger_test.cpp logger.cpp include/logger.h
	@mkdir -p $(@D)
	$(CXX) -I./include $(TEST_LOG_FLAGS) $(SANITIZER_TEST_FLAGS) ../tests/logger_test.cpp logger.cpp -o $@

test-simulation-mqtt: $(SIMULATION_MQTT_TEST)
	ASAN_OPTIONS=detect_leaks=1 ./$(SIMULATION_MQTT_TEST)

$(SIMULATION_MQTT_TEST): ../tests/simulationmqtt_test.cpp simulationmqtt.cpp mqtt.cpp include/simulationmqtt.h include/mqtt.h include/logger.h
	@mkdir -p $(@D)
	$(CXX) -I./include $(SANITIZER_TEST_FLAGS) ../tests/simulationmqtt_test.cpp simulationmqtt.cpp mqtt.cpp -pthread -lmosquitto -o $@

test-matrix-cache: $(MATRIX_CACHE_TEST)
	ASAN_OPTIONS=detect_leaks=1 ./$(MATRIX_CACHE_TEST)

$(MATRIX_CACHE_TEST): ../tests/matrixcache_test.cpp include/matrixcache.h ../rpi-rgb-led-matrix/include/graphics.h
	@mkdir -p $(@D)
	$(CXX) -I./include -I../rpi-rgb-led-matrix/include $(SANITIZER_TEST_FLAGS) ../tests/matrixcache_test.cpp -o $@

test-matrix-cache-native: $(MATRIX_CACHE_NATIVE_TEST)
	ASAN_OPTIONS=detect_leaks=0 ./$(MATRIX_CACHE_NATIVE_TEST)

$(MATRIX_CACHE_NATIVE_TEST): ../tests/matrixcache_test.cpp matrix.cpp bdf-font.cpp $(wildcard include/*.h)
	@mkdir -p $(@D)
	$(CXX) -D_SIMULATE -DMATRIX_CACHE_NATIVE -I./include -I../rpi-rgb-led-matrix/include $(WX_CFLAGS) $(SANITIZER_TEST_FLAGS) ../tests/matrixcache_test.cpp matrix.cpp bdf-font.cpp -o $@ $(WX_LDFLAGS)

sim rpi:
	$(MAKE) TARGET=$@ all

clean:
	rm -rf ../build/sim ../build/rpi ../build/tests
	rm -f *.o smartgirder

../smartgirder: $(BINARY)
	@if ! cmp -s $(BINARY) $@; then \
		if [ "$(STOP_RUNNING)" = "1" ]; then pkill smartgirder || true; fi; \
		rm -f $@; \
		cp $(BINARY) $@; \
	fi

nokill: build

smartgirder: build

$(BINARY): $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(OBJECTS) -o $@ $(LDLIBS)
	$(OBJDUMP) -Sdr $@ > $@.txt
	$(NM) -lnC $@ > $@.sym

OBJDUMP ?= objdump
NM ?= nm

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c -o $@ $<

-include $(OBJECTS:.o=.d)