SRC_DIR = src

.PHONY: all build check clean nokill sim rpi test-animation test-mqtt test-widget test-logger test-simulation-mqtt

all:
	$(MAKE) -C $(SRC_DIR) all

build:
	$(MAKE) -C $(SRC_DIR) build

check:
	$(MAKE) -C $(SRC_DIR) check

test-animation:
	$(MAKE) -C $(SRC_DIR) test-animation

test-mqtt:
	$(MAKE) -C $(SRC_DIR) test-mqtt

test-widget:
	$(MAKE) -C $(SRC_DIR) test-widget

test-logger:
	$(MAKE) -C $(SRC_DIR) test-logger

test-simulation-mqtt:
	$(MAKE) -C $(SRC_DIR) test-simulation-mqtt

sim rpi:
	$(MAKE) -C $(SRC_DIR) TARGET=$@ all

nokill:
	$(MAKE) -C $(SRC_DIR) nokill

clean:
	$(MAKE) -C $(SRC_DIR) clean
