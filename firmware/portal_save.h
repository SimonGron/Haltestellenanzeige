#pragma once

#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>

#include "efa.h"
#include "esphome/components/captive_portal/captive_portal.h"
#include "esphome/components/web_server/web_server.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/application.h"
#include "esphome/core/helpers.h"

namespace board {
inline std::atomic<bool> web_setup_open{false};

inline constexpr char stop_placeholder[] = "Haltestelle wählen";
inline std::mutex stop_select_mutex;
inline std::vector<StopChoice> choices;
inline std::vector<std::string> stop_options;

inline void set_choices(esphome::select::Select &select, std::vector<StopChoice> stops) {
  std::vector<std::string> labels;
  labels.reserve(stops.size());
  for (const auto &stop : stops) labels.push_back(stop_option(stop));

  esphome::FixedVector<const char *> options;
  options.init(labels.size() + 1);
  options.push_back(stop_placeholder);
  for (const auto &label : labels) options.push_back(label.c_str());

  // ESPHome's REST handler reads the option pointers from the HTTP task.
  std::lock_guard lock(stop_select_mutex);
  select.traits.set_options(options);
  stop_options.swap(labels);
  choices.swap(stops);
  select.publish_state(size_t{0});
}

inline std::string hostname() {
  return esphome::App.get_name() + ".local";
}

inline std::string local_url() {
  return "http://" + hostname() + "/";
}

// Register before ESPHome's handlers. During Wi-Fi setup no request may
// fall through to the regular REST API or the captive portal's OTA handler.
class PortalSave final : public AsyncWebHandler {
 public:
  PortalSave(esphome::web_server::WebServer *menu, esphome::select::Select *stop,
             esphome::text_sensor::TextSensor *status)
      : menu_(menu), stop_(stop), status_(status) {}

  bool canHandle(AsyncWebServerRequest *request) const override {
    if (!web_setup_open.load() || captive_portal().is_active()) return true;
    char url[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto path = request->url_to(url);
    return path == stop_path || path == stop_set_path || path == "/wifisave" || path == "/config.json" || path == "/update";
  }

  void handleRequest(AsyncWebServerRequest *request) override {
    if (!web_setup_open.load()) {
      request->send(403, "text/plain; charset=utf-8", "Einrichtungsfenster abgelaufen. Starte die Anzeige neu.");
      return;
    }

    char url[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto path = request->url_to(url);
    if (!captive_portal().is_active()) {
      if (path == stop_path && request->method() == HTTP_GET) {
        std::lock_guard lock(stop_select_mutex);
        menu_->handleRequest(request);
        return;
      }
      if (path == stop_set_path && request->method() == HTTP_POST) {
        auto option = request->arg("option");
        if (option.empty() || option.size() > 364) {
          request->send(400);
          return;
        }
        // Resolve the option on the main loop. ESPHome's default REST setter
        // defers an index, which could point to a different stop after a search.
        esphome::App.scheduler.set_timeout(menu_, nullptr, 0, [this, option]() {
          if (!web_setup_open.load()) return;
          if (!stop_->index_of(option.c_str()).value_or(0)) {
            status_->publish_state("Bitte erneut suchen");
            return;
          }
          stop_->make_call().set_option(option.c_str(), option.size()).perform();
        });
        request->send(200);
        return;
      }
    }
    if (!captive_portal().is_active() || !on_setup_network(request) || path == "/update" ||
        (request->method() != HTTP_GET && path != "/wifisave")) {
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
    if (path == "/0.css") {
      // Share the embedded stylesheet without exposing the REST API on the AP.
      menu_->handle_css_request(request);
    } else if (path == "/wifisave") {
      save_wifi(request);
    } else if (path == "/config.json") {
      captive_portal().handle_config(request);
    } else {
      constexpr std::string_view placeholder = "TOKEN_VALUE";
      std::string html = std::string(page_start) + form;
      html.replace(html.find(placeholder), placeholder.size(), form_token());
      send_page(request, html);
    }
  }

 private:
  static constexpr char stop_path[] = "/select/Haltestelle";
  static constexpr char stop_set_path[] = "/select/Haltestelle/set";
  esphome::web_server::WebServer *menu_;
  esphome::select::Select *stop_;
  esphome::text_sensor::TextSensor *status_;

  static esphome::captive_portal::CaptivePortal &captive_portal() {
    return *esphome::captive_portal::global_captive_portal;
  }

  static bool on_setup_network(AsyncWebServerRequest *request) {
    auto *raw = static_cast<httpd_req_t *>(*request);
    sockaddr_storage address{};
    socklen_t length = sizeof(address);
    if (getsockname(httpd_req_to_sockfd(raw), reinterpret_cast<sockaddr *>(&address), &length) != 0) return false;
    ip4_addr_t local{};
    if (address.ss_family == AF_INET) {
      local.addr = reinterpret_cast<const sockaddr_in &>(address).sin_addr.s_addr;
#if LWIP_IPV6
    } else if (address.ss_family == AF_INET6) {
      // The dual-stack HTTP server reports IPv4 clients as ::ffff:a.b.c.d.
      const auto &ip = reinterpret_cast<const sockaddr_in6 &>(address).sin6_addr;
      if (!IN6_IS_ADDR_V4MAPPED(&ip)) return false;
      std::memcpy(&local.addr, &ip.s6_addr[12], sizeof(local.addr));
#endif
    } else {
      return false;
    }
    return esphome::wifi::global_wifi_component->wifi_soft_ap_ip() == esphome::network::IPAddress(&local);
  }

  static void send_page(AsyncWebServerRequest *request, const std::string &html) {
    auto *response = request->beginResponse(200, "text/html; charset=utf-8", html);
    response->addHeader("Cache-Control", "no-store");
    response->addHeader("Content-Security-Policy", "frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
    // A normal form POST with no-referrer can send Origin: null, rejected by both guards.
    response->addHeader("Referrer-Policy", "same-origin");
    request->send(response);
  }

  static const std::string &form_token() {
    static const std::string token = [] {
      uint8_t bytes[16];
      esphome::random_bytes(bytes, sizeof(bytes));
      char value[esphome::format_hex_size(sizeof(bytes))];
      return std::string(esphome::format_hex_to(value, bytes, sizeof(bytes)));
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
    const auto token = request->arg("token");
    const auto &expected = form_token();
    if (token.size() != expected.size() ||
        !esphome::constant_time_equals(reinterpret_cast<const uint8_t *>(token.data()),
                                      reinterpret_cast<const uint8_t *>(expected.data()), expected.size())) {
      request->send(403, "text/plain; charset=utf-8", "Bitte das WLAN-Formular neu öffnen.");
      return;
    }
    auto ssid = request->arg("ssid");
    auto password = request->arg("psk");
    if (ssid.empty() || ssid.size() > 32 || password.size() > 64 ||
        ssid.find('\0') != ssid.npos || password.find('\0') != password.npos) {
      request->send(400, "text/plain; charset=utf-8", "Bitte WLAN und Passwort prüfen.");
      return;
    }
    const auto url = local_url();
    const auto html = std::string(page_start) + R"HTML(
<section class="panel">
  <h2>WLAN wird verbunden …</h2>
  <p>Wechsle zurück in dein Heim-WLAN. Sobald die Anzeige verbunden ist, kannst du deine Haltestelle auswählen.</p>
  <a class="action" href=")HTML" + url + R"HTML(">Webmenü öffnen</a>
  <p>Alternativ scanne den neuen QR-Code auf der Anzeige.</p>
</section>
</main></body></html>)HTML";
    send_page(request, html);
    auto *wifi = esphome::wifi::global_wifi_component;
    esphome::App.scheduler.set_timeout(wifi, "portal_save", 250, [wifi, ssid, password]() {
      if (captive_portal().is_active() && web_setup_open.load()) wifi->save_wifi_sta(ssid, password);
    });
  }

  static constexpr const char *page_start = R"HTML(<!doctype html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light dark">
<title>WLAN einrichten · Haltestellenanzeige</title>
<link rel="icon" href="data:">
<link rel="stylesheet" href="/0.css">
</head>
<body>
<main class="setup">
<header>
  <h1>HALTESTELLENANZEIGE</h1>
  <div class="current"><span class="stop" aria-hidden="true">H</span><strong>WLAN einrichten</strong></div>
</header>)HTML";

  static constexpr const char *form = R"HTML(
<section class="panel">
  <h2>Heim-WLAN</h2>
  <p>Wähle ein 2,4-GHz-Netz oder gib den Namen ein.</p>
  <form method="post" action="/wifisave">
    <input type="hidden" name="token" value="TOKEN_VALUE">
    <label id="scan" hidden>Netzwerk
      <select id="networks" disabled></select>
    </label>
    <label id="manual">WLAN-Name
      <input id="ssid" name="ssid" required maxlength="32" autocomplete="off" autocapitalize="none" spellcheck="false">
    </label>
    <label>Passwort
      <input id="psk" name="psk" type="password" maxlength="64" autocomplete="off" autocapitalize="none" spellcheck="false">
    </label>
    <label class="reveal"><input id="show" type="checkbox">Passwort anzeigen</label>
    <button type="submit">Verbinden</button>
  </form>
</section>
</main>
<script>
const ssid = document.getElementById('ssid');
const networks = document.getElementById('networks');
document.getElementById('show').onchange = event => {
  document.getElementById('psk').type = event.target.checked ? 'text' : 'password';
};
function selectNetwork() {
  const manual = networks.selectedIndex === networks.options.length - 1;
  document.getElementById('manual').hidden = ssid.disabled = !manual;
  networks.name = manual ? '' : 'ssid';
  networks.required = !manual;
}
fetch('/config.json').then(response => response.json()).then(({aps}) => {
  const names = new Set(aps.map(ap => ap.ssid).filter(Boolean));
  if (!names.size || ssid.value || document.activeElement === ssid) return;
  networks.add(new Option('WLAN wählen', ''));
  for (const name of names) networks.add(new Option(name, name));
  networks.add(new Option('Manuell eingeben', ''));
  networks.onchange = selectNetwork;
  networks.disabled = false;
  document.getElementById('scan').hidden = false;
  selectNetwork();
}).catch(() => {}); // Manual entry works without a scan or JavaScript.
</script>
</body></html>)HTML";
};
}  // namespace board
