#pragma once
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esphome/core/application.h"
#include "esphome/components/json/json_util.h"
#include "efa.h"

namespace board {
class DepartureRequest {
 public:
  using Done = std::function<void(bool, std::vector<Departure>)>;
  bool busy() const { return busy_; }

  bool start(std::string url, Done done) {
    if (busy_) return false;
    url_ = std::move(url);
    done_ = std::move(done);
    busy_ = true;
    if (xTaskCreate(run, "vrr_http", 8192, this, 4, nullptr) == pdPASS) return true;
    busy_ = false;
    return false;
  }

 private:
  static constexpr size_t limit = 512 * 1024;
  void fetch() {
    esp_http_client_config_t config{};
    config.url = url_.c_str();
    config.timeout_ms = 20000;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    auto client = esp_http_client_init(&config);
    auto err = client ? esp_http_client_open(client, 0) : ESP_ERR_NO_MEM;
    std::string body;
    int status = -1;
    if (err == ESP_OK) {
      auto length = esp_http_client_fetch_headers(client);
      status = esp_http_client_get_status_code(client);
      if (length < 0 || length > static_cast<int64_t>(limit) || status != 200) err = ESP_FAIL;
      char chunk[1024];
      // Header parsing can receive the entire body before our first read.
      // Drain the client buffer even when the transport already reports completion.
      while (err == ESP_OK) {
        int count = esp_http_client_read(client, chunk, sizeof(chunk));
        if (count == 0 && esp_http_client_is_complete_data_received(client)) break;
        if (count <= 0 || size_t(count) > limit - body.size()) err = ESP_FAIL;
        else body.append(chunk, count);
      }
    }
    const int socket_error = client && err != ESP_OK ? esp_http_client_get_errno(client) : 0;
    int tls_code = 0;
    int tls_flags = 0;
    const auto tls_error = client && err != ESP_OK
        ? esp_http_client_get_and_clear_last_tls_error(client, &tls_code, &tls_flags)
        : ESP_OK;
    if (client) esp_http_client_cleanup(client);
    std::vector<Departure> rows;
    bool ok = err == ESP_OK && status == 200 && !body.empty();
    if (ok) {
      JsonDocument filter;
      auto event = filter["stopEvents"][0].to<JsonObject>();
      event["realtimeStatus"] = true;
      event["isCancelled"] = true;
      event["departureTimeEstimated"] = true;
      event["departureTimePlanned"] = true;
      event["transportation"]["number"] = true;
      event["transportation"]["disassembledName"] = true;
      event["transportation"]["destination"]["name"] = true;
      JsonDocument doc(esphome::json::heap_json_allocator());
      ok = !filter.overflowed() && !deserializeJson(doc, body, DeserializationOption::Filter(filter))
          && read_departures(doc.as<JsonObject>(), rows);
    }
    if (!ok) {
      ESP_LOGW("departures", "VRR %s, HTTP %d, %u bytes, socket errno %d, TLS %s (%d, flags 0x%x)",
               esp_err_to_name(err), status, unsigned(body.size()), socket_error,
               esp_err_to_name(tls_error), tls_code, unsigned(tls_flags));
    }
    // Publish rows on the ESPHome loop, where the display reads them.
    esphome::App.scheduler.set_timeout(nullptr, "vrr_result", 0, [this, ok, rows = std::move(rows)]() mutable {
      busy_ = false;
      done_(ok, std::move(rows));
    });
  }
  static void run(void *arg) {
    static_cast<DepartureRequest *>(arg)->fetch();
    vTaskDelete(nullptr);
  }
  bool busy_{false};
  std::string url_;
  Done done_;
};
}  // namespace board
