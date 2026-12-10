#pragma once

#include <buddy/filename_defs.hpp>
#include <feature/cancel_object/cancel_object.hpp>
#include <freertos/mutex.hpp>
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

// Only the completed job currently awaiting operator input can be confirmed.
class Store {
public:
    void begin() {
        std::lock_guard lock(mutex);
        pending.reset();
        declared = 0;
    }

    // Called on the Marlin thread for explicit M486 T declarations only.
    void declare_count(int count) {
        declared = declared == 0 && count > 0 && count <= buddy::CancelObject::max_object_count ? count : -1;
    }

    void finish(Result result, const buddy::CancelObject::State &objects) {
        // object_count alone is a high-water mark. Sparse object IDs can inflate it.
        const int named = filename_quantity(result.filename);
        const int planned = declared == 0 ? named : declared;
        const bool consistent = declared == 0 ? objects.object_count <= named
                                              : objects.object_count == declared && (!named || named == declared);
        if (planned > 0 && consistent && (objects.cancelled_objects >> planned).none()) {
            result.planned = planned;
            result.count = planned - static_cast<int>(objects.cancelled_objects.count());
        }
        std::lock_guard lock(mutex);
        pending = result;
    }

    std::optional<Result> for_job(uint16_t id) {
        std::lock_guard lock(mutex);
        return pending && pending->job_id == id ? pending : std::nullopt;
    }

    std::optional<Result> confirm(uint16_t id, int count) {
        std::lock_guard lock(mutex);
        if (!pending || pending->job_id != id || count < 0 || count > pending->maximum_good_count()) {
            return std::nullopt;
        }
        pending->count = count;
        return std::exchange(pending, std::nullopt);
    }

private:
    freertos::Mutex mutex;
    int declared = 0;
    std::optional<Result> pending;
};

void send_confirmed(const Result &result);

inline Store &store() {
    static Store instance;
    return instance;
}
} // namespace print_review
