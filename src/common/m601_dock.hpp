#pragma once

#include <cstdint>
#include <optional>

namespace marlin_server {

enum class PauseSource { Other, M601 };

// A request lasts until the park step. Keep the pickup target until the tool is selected.
struct M601Dock {
    bool requested = false;
    std::optional<uint8_t> tool;

    void begin(PauseSource source) {
        tool.reset();
        requested = source == PauseSource::M601;
    }

    float park_clearance(float normal, bool homed) const {
        return requested && homed && normal < 100.0f ? 100.0f : normal;
    }

    bool take_request(bool enabled, bool homed) {
        const bool dock = requested && enabled && homed;
        requested = false;
        return dock;
    }

    // The XL power panic record previously had two padding bytes here.
    uint16_t snapshot() const {
        return tool ? 0xD400u + *tool : 0;
    }

    void restore(uint16_t value, uint8_t count) {
        tool.reset();
        if (value >= 0xD400u && value < 0xD400u + count) {
            tool = static_cast<uint8_t>(value - 0xD400u);
        }
    }
};

} // namespace marlin_server
