PILOT_BUILD ?= $(shell git rev-list --count HEAD)
PILOT_VERSION := -PILOT+$(PILOT_BUILD)

PILOT_MODELS := coreone mk4 xl mk3.5
.PHONY: $(PILOT_MODELS) test-review
STOCK_DIR := $(CURDIR)/scratch/v$(shell cat version.txt)
$(PILOT_MODELS): MODEL_DIR = $(STOCK_DIR)/$@
coreone: AUX_RESOURCES = -DANFC_BINARY_PATH:FILEPATH="$(MODEL_DIR)/fw-anfc.bin" \
  -DXBUDDY_EXTENSION_BINARY_PATH:FILEPATH="$(MODEL_DIR)/fw-xbuddy-extension.bin"
xl: AUX_RESOURCES = -DDWARF_BINARY_PATH:FILEPATH="$(MODEL_DIR)/fw-dwarf.bin" \
  -DMODULARBED_BINARY_PATH:FILEPATH="$(MODEL_DIR)/fw-modularbed.bin" \
  -DXL_CAN_BINARY_PATH:FILEPATH="$(MODEL_DIR)/fw-xl_can.bin" \
  -DTOOL_OFFSET_SENSOR_BINARY_PATH:FILEPATH="$(MODEL_DIR)/fw-tool_offset_sensor.bin" \
  -DHTCONTROLLER_BINARY_PATH:FILEPATH="$(MODEL_DIR)/fw-htcontroller.bin"
$(PILOT_MODELS):
	PATH="$(CURDIR)/scratch/arm-gnu-toolchain-13.3.rel1-darwin-arm64-arm-none-eabi/bin:$(CURDIR)/.venv/bin:$(PATH)" \
	.venv/bin/python utils/build.py --build-dir build/pilot --skip-bootstrap --preset $@ --build-type release --bootloader yes \
	  --version-suffix=$(PILOT_VERSION) --version-suffix-short=$(PILOT_VERSION) \
	  --toolchain cmake/AnyGccArmNoneEabi.cmake --no-store-output \
	  -DBUILD_NUMBER:STRING=$(PILOT_BUILD) -DPILOT_RELEASE_ESP_DIR:PATH="$(MODEL_DIR)" $(AUX_RESOURCES)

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
