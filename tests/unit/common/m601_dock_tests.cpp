#include <common/m601_dock.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace marlin_server;

TEST_CASE("Only an M601 with a homed toolchanger requests a single dock") {
    M601Dock dock;
    dock.begin(PauseSource::Other);
    REQUIRE_FALSE(dock.take_request(true, true));
    dock.begin(PauseSource::M601);
    REQUIRE_FALSE(dock.take_request(false, true));
    REQUIRE_FALSE(dock.take_request(true, true));
    dock.begin(PauseSource::M601);
    REQUIRE_FALSE(dock.take_request(true, false));
    dock.begin(PauseSource::M601);
    REQUIRE(dock.take_request(true, true));
    REQUIRE_FALSE(dock.take_request(true, true));
}

TEST_CASE("Paused XL restores the physical pickup target without repeating the dock") {
    M601Dock dock;
    REQUIRE(dock.snapshot() == 0);
    for (uint8_t index = 0; index < 5; ++index) {
        dock.tool = index;
        M601Dock recovered;
        recovered.restore(dock.snapshot(), 5);
        REQUIRE(recovered.tool == index);
        REQUIRE_FALSE(recovered.take_request(true, true));
        recovered.begin(PauseSource::Other);
        REQUIRE_FALSE(recovered.tool);
    }
    dock.restore(dock.snapshot(), 2);
    REQUIRE_FALSE(dock.tool);
    dock.restore(0xffff, 5);
    REQUIRE_FALSE(dock.tool);
    dock.restore(0, 5);
    REQUIRE_FALSE(dock.tool);
}

TEST_CASE("Only pending homed XL M601 pauses increase bed clearance") {
    M601Dock dock;
    dock.begin(PauseSource::Other);
    REQUIRE(dock.park_clearance(20, true) == 20);
    dock.begin(PauseSource::M601);
    REQUIRE(dock.park_clearance(20, false) == 20);
    REQUIRE(dock.park_clearance(20, true) == 100);
    REQUIRE(dock.park_clearance(120, true) == 120);
    REQUIRE(dock.take_request(true, true));
    REQUIRE(dock.park_clearance(20, true) == 20);
}
