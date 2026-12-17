#pragma once

#include <buddy/filename_defs.hpp>
#include <feature/cancel_object/cancel_object.hpp>
#include <freertos/mutex.hpp>
#include <array>
#include <charconv>
#include <cstdint>
#include <ctime>
#include <mutex>
#include <optional>
#include <utility>
#include <string_view>

namespace print_review {

struct Result {
    uint16_t job_id;
    char filename[filename_defs::filename_buffer_size] {};
    time_t completed_at = -1;
    int planned = 0; // Zero means no reliable declaration.
    int count = 0;
    int cancelled = 0;
    uint32_t elapsed_s = 0;
    uint8_t progress = 0;
    bool aborted = false;
    int32_t filament_mm = -1;
    const char *reason = "";

    uint16_t maximum_good_count() const { return planned > 0 ? planned : UINT16_MAX; }
};

// Production basenames can carry one underscore-delimited qty token, e.g. fan-riser_qty50_mgmt-798.
inline int filename_quantity(std::string_view filename) {
    const auto stem = filename.substr(0, filename.rfind('.'));
    constexpr std::string_view marker = "_qty";
    const auto pos = stem.find(marker);
    if (pos == stem.npos || stem.find(marker, pos + marker.size()) != stem.npos) {
        return 0;
    }
    const auto tail = stem.substr(pos + marker.size());
    const auto digits = tail.substr(0, tail.find('_'));
    int count = 0;
    const auto [end, error] = std::from_chars(digits.begin(), digits.end(), count);
    return error == std::errc {} && end == digits.end() && count > 0 && count <= buddy::CancelObject::max_object_count ? count : 0;
}

// Indexed by slicer ID. '-' prints, '0' skips the reason, '1' through '7' match the menu.
using ObjectReasons = std::array<char, buddy::CancelObject::max_object_count + 1>;

class Store {
public:
    void begin(float extruded = -1) {
        std::lock_guard lock(mutex);
        pending.reset();
        reasons.fill('-');
        reasons.back() = 0;
        prompted_id = -1;
        report_pending = false;
        initial_mm = extruded;
        declared = 0;
    }

    void changed(int id, bool cancelled, uint8_t code) {
        std::lock_guard lock(mutex);
        if (pending || id < 0 || id >= buddy::CancelObject::max_object_count) {
            return;
        }
        if (id == prompted_id) {
            prompted_id = -1; // Restoring this part invalidates its open dialog.
        }
        reasons[id] = cancelled ? '0' + (code <= 7 ? code : 0) : '-';
    }

    // The GUI can have only one part dialog open. Other parts may change remotely.
    void prompt(int id) {
        std::lock_guard lock(mutex);
        prompted_id = id;
    }

    void annotate(uint8_t code) {
        std::lock_guard lock(mutex);
        const int id = std::exchange(prompted_id, -1);
        if (id >= 0 && id < buddy::CancelObject::max_object_count && reasons[id] == '0' && code <= 7) {
            reasons[id] = '0' + code;
        }
    }

    bool snapshot(uint16_t job_id, ObjectReasons &out) {
        std::lock_guard lock(mutex);
        if (!pending || pending->job_id != job_id) {
            return false;
        }
        out = reasons;
        return true;
    }

    // Called on the Marlin thread for explicit M486 T declarations only.
    void declare_count(int count) {
        declared = declared == 0 && count > 0 && count <= buddy::CancelObject::max_object_count ? count : -1;
    }

    void finish(Result result, const buddy::CancelObject::State &objects, float extruded = -1) {
        result.cancelled = static_cast<int>(objects.cancelled_objects.count());
        if (initial_mm >= 0 && extruded >= initial_mm) {
            result.filament_mm = static_cast<int32_t>(extruded - initial_mm);
        }
        // object_count alone is a high-water mark. Sparse object IDs can inflate it.
        const int named = filename_quantity(result.filename);
        const int planned = declared == 0 ? named : declared;
        const bool consistent = declared == 0 ? objects.object_count <= named
                                              : objects.object_count == declared && (!named || named == declared);
        if (planned > 0 && consistent && (objects.cancelled_objects >> planned).none()) {
            result.planned = planned;
            result.count = result.aborted ? 0 : planned - result.cancelled;
        }
        std::lock_guard lock(mutex);
        for (int id = 0; id < buddy::CancelObject::max_object_count; ++id) {
            if (!objects.cancelled_objects.test(id)) {
                reasons[id] = '-';
            } else if (reasons[id] < '0' || reasons[id] > '7') {
                reasons[id] = '0';
            }
        }
        pending = result;
        report_pending = true;
    }

    std::optional<Result> take_report(uint16_t id) {
        std::lock_guard lock(mutex);
        if (!report_pending || !pending || pending->job_id != id) {
            return std::nullopt;
        }
        report_pending = false;
        return pending;
    }

    std::optional<Result> for_job(uint16_t id) {
        std::lock_guard lock(mutex);
        return pending && !pending->aborted && pending->job_id == id ? pending : std::nullopt;
    }

    std::optional<Result> confirm(uint16_t id, int count) {
        std::lock_guard lock(mutex);
        if (!pending || pending->aborted || pending->job_id != id || count < 0 || count > pending->maximum_good_count()) {
            return std::nullopt;
        }
        pending->count = count;
        return std::exchange(pending, std::nullopt);
    }

private:
    freertos::Mutex mutex;
    ObjectReasons reasons {};
    int prompted_id = -1;
    bool report_pending = false;
    float initial_mm = -1;
    int declared = 0;
    std::optional<Result> pending;
};

void send_report(const Result &result);
void send_confirmed(const Result &result);

inline Store &store() {
    static Store instance;
    return instance;
}
} // namespace print_review
