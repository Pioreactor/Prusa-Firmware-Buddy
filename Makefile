PILOT_BUILD ?= $(shell git rev-list --count HEAD)
PILOT_VERSION := -PILOT+$(PILOT_BUILD)

.PHONY: coreone mk4 xl test-review
coreone: ESP_DIR := scratch/stock
mk4: ESP_DIR := scratch/stock-mk4
xl: ESP_DIR := scratch/stock-xl
xl: XL_RESOURCES = -DDWARF_BINARY_PATH:FILEPATH="$(CURDIR)/$(ESP_DIR)/fw-dwarf.bin" \
  -DMODULARBED_BINARY_PATH:FILEPATH="$(CURDIR)/$(ESP_DIR)/fw-modularbed.bin" \
  -DXL_CAN_BINARY_PATH:FILEPATH="$(CURDIR)/$(ESP_DIR)/fw-xl_can.bin" \
  -DTOOL_OFFSET_SENSOR_BINARY_PATH:FILEPATH="$(CURDIR)/$(ESP_DIR)/fw-tool_offset_sensor.bin" \
  -DHTCONTROLLER_BINARY_PATH:FILEPATH="$(CURDIR)/$(ESP_DIR)/fw-htcontroller.bin"
coreone mk4 xl:
	PATH="$(CURDIR)/scratch/arm-gnu-toolchain-13.3.rel1-darwin-arm64-arm-none-eabi/bin:$(CURDIR)/.venv/bin:$(PATH)" \
	.venv/bin/python utils/build.py --build-dir build/pilot --skip-bootstrap --preset $@ --build-type release --bootloader yes \
	  --version-suffix=$(PILOT_VERSION) --version-suffix-short=$(PILOT_VERSION) \
	  --toolchain cmake/AnyGccArmNoneEabi.cmake --no-store-output \
	  -DBUILD_NUMBER:STRING=$(PILOT_BUILD) -DPILOT_RELEASE_ESP_DIR:PATH="$(CURDIR)/$(ESP_DIR)" $(XL_RESOURCES)

test-review:
	PATH="$(CURDIR)/.dependencies/cmake-3.28.3/bin:$(CURDIR)/.venv/bin:$(PATH)" \
	.venv/bin/python utils/build_tests.py print_review_tests json_tests
	build/tests/tests/unit/common/print_review_tests
	build/tests/tests/unit/common/json_tests

.PHONY: test-connect
test-connect:
	PATH="$(CURDIR)/.dependencies/cmake-3.28.3/bin:$(CURDIR)/.venv/bin:$(PATH)" \
	.venv/bin/python utils/build_tests.py connect_tests connect_planner_tests connect_registration_tests
	build/tests/tests/unit/connect/connect_tests
	build/tests/tests/unit/connect/connect_planner_tests
	build/tests/tests/unit/connect/connect_registration_tests
