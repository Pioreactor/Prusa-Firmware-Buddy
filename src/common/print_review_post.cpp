#include "print_review.hpp"
#include <config_store/store_instance.hpp>
#include "farm_name.hpp"
#include <async_job/async_job.hpp>
#include <http/socket_connection_factory.hpp>
#include <json_encode.h>
#include <otp.hpp>
#include <charconv>
#include <cstdio>
#include <cstring>

namespace print_review {
namespace {

class ReceiptRequest final : public http::Request {
public:
    ReceiptRequest(const char *path, std::string_view body)
        : path(path), remaining(body) {}
    const char *url() const override { return path; }
    const char *connection() const override { return "close"; }
    http::Method method() const override { return http::Post; }
    http::ContentType content_type() const override { return http::ContentType::ApplicationJson; }

    std::variant<size_t, http::Error> write_body_chunk(char *out, size_t capacity) override {
        const size_t n = std::min(capacity, remaining.size());
        memcpy(out, remaining.data(), n);
        remaining.remove_prefix(n);
        return n;
    }

private:
    const char *path;
    std::string_view remaining;
};

bool receipt_path(const std::string_view filename, char (&path)[64]) {
    const auto extension = filename.rfind('.');
    if (extension == filename.npos) {
        return false;
    }
    const auto stem = filename.substr(0, extension);
    constexpr std::string_view marker = "_mgmt-";
    const auto pos = stem.rfind(marker);
    if (pos == stem.npos || pos == 0) {
        return false;
    }
    const auto digits = stem.substr(pos + marker.size());
    uint32_t item_id = 0;
    const auto [end, error] = std::from_chars(digits.begin(), digits.end(), item_id);
    if (error != std::errc {} || !item_id || end != digits.end()) {
        return false;
    }
    snprintf(path, sizeof(path), "/api/v1/inventory/%lu/build-receipts", static_cast<unsigned long>(item_id));
    return true;
}

// One network worker serializes both posts. Keep the large buffers off its stack.
static ObjectReasons report_reasons;

void post(const Result &result, bool report) {
    const std::string_view filename(result.filename);
    char path[64] = "/api/v1/print-runs";
    if (!report && !receipt_path(filename, path)) {
        return;
    }
    serial_nr_t serial {};
    if (!otp_get_serial_nr(serial)) {
        return;
    }

    char planned[32] {}, completed[48] {};
    if (result.planned) {
        snprintf(planned, sizeof(planned), ",\"planned\":%d", result.planned);
    }
    if (result.completed_at > 0) {
        snprintf(completed, sizeof(completed), ",\"completed_at\":%lld", static_cast<long long>(result.completed_at));
    }
    JSONIFY_STR(filename);
    auto hostname = config_store().hostname.get();
    normalize_printer_name(hostname.data());
    const std::string_view name(hostname.data());
    JSONIFY_STR(name);
    static char body[672 + sizeof(ObjectReasons)];
    const auto last = report ? std::string_view(report_reasons.data()).find_last_not_of('-') : std::string_view::npos;
    const int length = last == std::string_view::npos ? 0 : static_cast<int>(last + 1);
    const int n = report ? snprintf(body, sizeof(body),
        R"({"printer":"%s","printer_name":"%.*s","job_id":%u,"filename":"%.*s","outcome":"%s","reason":"%s","cancelled":%d,"object_reasons":"%.*s","elapsed_s":%lu,"progress":%u,"filament_mm":%ld%s%s})",
        serial.data(), int(name_escaped.size()), name_escaped.data(), static_cast<unsigned>(result.job_id), int(filename_escaped.size()), filename_escaped.data(),
        result.aborted ? "aborted" : "finished", result.reason, result.cancelled, length, report_reasons.data(), static_cast<unsigned long>(result.elapsed_s),
        static_cast<unsigned>(result.progress), static_cast<long>(result.filament_mm), planned, completed)
        : snprintf(body, sizeof(body),
        R"({"print_result":{"printer":"%s","job_id":%u,"filename":"%.*s","good_count":%d%s%s}})",
        serial.data(), static_cast<unsigned>(result.job_id), int(filename_escaped.size()), filename_escaped.data(),
        result.count, planned, completed);
    if (n < 0 || static_cast<size_t>(n) >= sizeof(body)) {
        return;
    }

    for (int attempt = 0; attempt < 3; ++attempt) {
        if (attempt) {
            osDelay(attempt * 1000);
        }
        http::SocketConnectionFactory factory("mgmt.local", 80, 3);
        ReceiptRequest request(path, { body, static_cast<size_t>(n) });
        const auto response = http::HttpClient(factory).send(request);
        if (const auto *reply = std::get_if<http::Response>(&response)) {
            const int status = static_cast<int>(reply->status);
            if (status < 500 && status != 408 && status != 429) {
                return;
            }
        }
    }
}

// Both submissions originate on the GUI thread. Keep separate slots so an
// in-flight run log cannot suppress the operator's inventory receipt.
void submit(const Result &result, bool report) {
    static AsyncJobExecutor network_worker;
    struct Slot {
        AsyncJob job;
        Result value {};
    };
    static Slot slots[2];
    auto &slot = slots[report];
    if (!slot.job.is_active()) {
        if (report && !store().snapshot(result.job_id, report_reasons)) {
            return;
        }
        slot.value = result;
        slot.job.issue([report](AsyncJobExecutionControl &) {
            post(slots[report].value, report);
        }, network_worker);
    }
}
} // namespace

void send_report(const Result &result) {
    submit(result, true);
}

void send_confirmed(const Result &result) {
    submit(result, false);
}
} // namespace print_review
