SRC_DIR = src

.PHONY: all build check clean nokill sim rpi

all:
	$(MAKE) -C $(SRC_DIR)

build:
	$(MAKE) -C $(SRC_DIR) build

check:
	$(MAKE) -C $(SRC_DIR) check

sim rpi:
	$(MAKE) -C $(SRC_DIR) TARGET=$@ all

nokill:
	$(MAKE) -C $(SRC_DIR) nokill

clean:
	$(MAKE) -C $(SRC_DIR) clean
