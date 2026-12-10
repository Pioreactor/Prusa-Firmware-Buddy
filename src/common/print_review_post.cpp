#include "print_review.hpp"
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

void post(const Result &result) {
    const std::string_view filename(result.filename);
    const auto extension = filename.rfind('.');
    if (extension == filename.npos) {
        return;
    }
    const auto stem = filename.substr(0, extension);
    constexpr std::string_view marker = "_mgmt-";
    const auto pos = stem.rfind(marker);
    if (pos == stem.npos || pos == 0) {
        return;
    }
    const auto digits = stem.substr(pos + marker.size());
    uint32_t item_id = 0;
    const auto [end, error] = std::from_chars(digits.begin(), digits.end(), item_id);
    if (error != std::errc {} || !item_id || end != digits.end()) {
        return;
    }
    serial_nr_t serial {};
    if (!otp_get_serial_nr(serial)) {
        return;
    }

    char path[64];
    snprintf(path, sizeof(path), "/api/v1/inventory/%lu/build-receipts", static_cast<unsigned long>(item_id));
    char planned[32] {}, completed[48] {};
    if (result.planned) {
        snprintf(planned, sizeof(planned), ",\"planned\":%d", result.planned);
    }
    if (result.completed_at > 0) {
        snprintf(completed, sizeof(completed), ",\"completed_at\":%lld", static_cast<long long>(result.completed_at));
    }
    JSONIFY_STR(filename);
    char body[640];
    const int n = snprintf(body, sizeof(body),
        "{\"print_result\":{\"printer\":\"%s\",\"job_id\":%u,\"filename\":\"%.*s\",\"good_count\":%d%s%s}}",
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

} // namespace

void send_confirmed(const Result &result) {
    // Isolate network waits from the shared G-code/file worker. The GUI is the sole producer.
    static AsyncJobExecutor network_worker;
    static AsyncJob job;
    static std::optional<Result> sending;
    if (!job.is_active()) {
        sending = result;
        job.issue([](AsyncJobExecutionControl &) {
            post(*sending);
            sending.reset();
        }, network_worker);
    }
}
} // namespace print_review
