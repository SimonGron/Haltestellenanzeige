#pragma once

#include <atomic>
#include <cstring>

#include <esp_timer.h>
#include <esp_random.h>

#include "esphome/components/captive_portal/captive_portal.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/application.h"
#include "board_logic.h"

namespace board {
inline uint64_t uptime_ms() { return esp_timer_get_time() / 1000; }

inline bool key_window_open() { return uptime_ms() < setup_window_ms; }
inline std::atomic<bool> web_setup_open{true};

inline std::string local_url() {
  return std::string("http://") + esphome::App.get_name().c_str() + ".local/";
}

// Registered before the ESPHome web handlers so the setup deadline and POST
// requirement also apply to the built-in captive portal routes.
class PortalSave final : public AsyncWebHandler {
 public:
  bool canHandle(AsyncWebServerRequest *request) const override {
    if (!web_setup_open.load()) return true;
    char url[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto path = request->url_to(url);
    return path == "/wifisave" || path == "/config.json" || path == "/update" ||
           (request->method() == HTTP_GET && captive_portal().is_active());
  }

  void handleRequest(AsyncWebServerRequest *request) override {
    if (!web_setup_open.load()) {
      request->send(403, "text/plain; charset=utf-8", "Einrichtungsfenster abgelaufen. Starte die Anzeige neu.");
      return;
    }

    char url[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto path = request->url_to(url);
    if (path == "/update" || !captive_portal().is_active() || !on_setup_network(request)) {
      request->send(404);
      return;
    }
    char ip[esphome::network::IP_ADDRESS_BUFFER_SIZE];
    const std::string host = esphome::wifi::global_wifi_component->wifi_soft_ap_ip().str_to(ip);
    const auto origin = request->get_header("Origin");
    const auto canonical = "http://" + host;
    if (origin && *origin != canonical) {
      request->send(403);
      return;
    }
    const auto requested_host = request->get_header("Host");
    if (!requested_host || (*requested_host != host && *requested_host != host + ":80")) {
      if (request->method() == HTTP_GET) request->redirect(canonical + "/");
      else request->send(403);
      return;
    }
    if (path == "/wifisave") {
      save_wifi(request);
    } else if (path == "/config.json") {
      captive_portal().handle_config(request);
    } else {
      std::string html(form);
      html.replace(html.find("TOKEN_VALUE"), 11, form_token());
      send_page(request, html.c_str());
    }
  }

 private:
  static esphome::captive_portal::CaptivePortal &captive_portal() {
    return *esphome::captive_portal::global_captive_portal;
  }

  static bool on_setup_network(AsyncWebServerRequest *request) {
    auto *raw = static_cast<httpd_req_t *>(*request);
    sockaddr_storage address{};
    socklen_t length = sizeof(address);
    if (getsockname(httpd_req_to_sockfd(raw), reinterpret_cast<sockaddr *>(&address), &length) != 0) return false;
    char local[INET_ADDRSTRLEN];
    if (address.ss_family != AF_INET) return false;
    const auto &ip = reinterpret_cast<const sockaddr_in &>(address).sin_addr;
    char ap_ip[esphome::network::IP_ADDRESS_BUFFER_SIZE];
    auto *wifi = esphome::wifi::global_wifi_component;
    return inet_ntop(AF_INET, &ip, local, sizeof(local)) != nullptr &&
           std::strcmp(wifi->wifi_soft_ap_ip().str_to(ap_ip), local) == 0;
  }

  static void send_page(AsyncWebServerRequest *request, const char *html) {
    auto *response = request->beginResponse(200, "text/html; charset=utf-8", html);
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  }

  static const std::string &form_token() {
    static const std::string token = [] {
      uint8_t bytes[16];
      esp_fill_random(bytes, sizeof(bytes));
      constexpr char hex[] = "0123456789abcdef";
      std::string value;
      for (auto byte : bytes) {
        value += hex[byte >> 4];
        value += hex[byte & 15];
      }
      return value;
    }();
    return token;
  }

  static void save_wifi(AsyncWebServerRequest *request) {
    if (request->method() != HTTP_POST) {
      auto *response = request->beginResponse(400, "text/plain; charset=utf-8", "Bitte das WLAN-Formular neu öffnen.");
      httpd_resp_set_status(*request, "405 Method Not Allowed");
      response->addHeader("Allow", "POST");
      request->send(response);
      return;
    }
    const auto *raw = static_cast<httpd_req_t *>(*request);
    if (std::strchr(raw->uri, '?') || !request->hasArg("ssid") || !request->hasArg("psk")) {
      request->send(400, "text/plain; charset=utf-8", "Bitte das WLAN-Formular verwenden.");
      return;
    }
    if (!request->hasArg("token") || request->arg("token") != form_token()) {
      request->send(403, "text/plain; charset=utf-8", "Bitte das WLAN-Formular neu öffnen.");
      return;
    }
    auto ssid = request->arg("ssid");
    auto password = request->arg("psk");
    if (ssid.empty() || ssid.size() > 32 || password.size() > 64) {
      request->send(400, "text/plain; charset=utf-8", "Bitte WLAN und Passwort prüfen.");
      return;
    }
    const auto url = local_url();
    const auto html = std::string("<!doctype html><html lang=de><meta charset=utf-8>"
        "<meta name=viewport content='width=device-width,initial-scale=1'>"
        "<title>WLAN-Einrichtung</title><h1>WLAN wird verbunden</h1>"
        "<p>Du kannst dieses Portal jetzt schließen. Verbinde dein Handy oder deinen Computer "
        "wieder mit deinem normalen WLAN.</p><p>Öffne dort <a href='") + url + "'>" + url +
        "</a>, um die Anzeige einzurichten.</p></html>";
    send_page(request, html.c_str());
    auto *wifi = esphome::wifi::global_wifi_component;
    esphome::App.scheduler.set_timeout(wifi, "portal_save", 250, [wifi, ssid, password]() {
      if (captive_portal().is_active() && web_setup_open.load()) wifi->save_wifi_sta(ssid, password);
    });
  }

  static constexpr const char *form = R"HTML(<!doctype html>
<html lang="de">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>WLAN einrichten</title>
<style>
body { max-width: 27rem; margin: 2rem auto; padding: 0 1rem; font: 1rem system-ui; }
label { display: block; margin: 1rem 0; }
input, button { font: inherit; padding: .5rem; }
input { display: block; width: 100%; box-sizing: border-box; }
</style>
<h1>WLAN einrichten</h1>
<form method="post" action="/wifisave">
  <input type="hidden" name="token" value="TOKEN_VALUE">
  <label>WLAN-Name auswählen oder eingeben
    <input name="ssid" required maxlength="32" list="networks">
  </label>
  <datalist id="networks"></datalist>
  <label>WLAN-Passwort
    <input name="psk" type="password" maxlength="64">
  </label>
  <button type="submit">Verbinden</button>
</form>
<script>
fetch('/config.json').then(response => response.json()).then(({aps}) => {
  for (const {ssid} of aps) {
    if (!ssid) continue;
    const option = document.createElement('option');
    option.value = ssid;
    document.getElementById('networks').append(option);
  }
}).catch(() => {});
</script>
</html>)HTML";
};
}  // namespace board
