#include "communication_host.hpp"
#include "device_trace.hpp"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs_flash.h"
#include <cstring>

namespace smartelevator::esp32_platform {
namespace {
constexpr EventBits_t connected = BIT0, disconnected = BIT1;
struct Station {
    EventGroupHandle_t events = nullptr;
    esp_netif_t *netif = nullptr;
    esp_event_handler_instance_t wifi_handler = nullptr, ip_handler = nullptr;
    bool network = false, loop = false, wifi = false, started = false, nvs = false;
    ~Station() {
        if (started)
            esp_wifi_stop();
        if (wifi_handler)
            esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_handler);
        if (ip_handler)
            esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, ip_handler);
        if (wifi)
            esp_wifi_deinit();
        if (netif)
            esp_netif_destroy_default_wifi(netif);
        if (loop)
            esp_event_loop_delete_default();
        // ESP-IDF's process-wide esp_netif_deinit is not supported; do not call it.
        if (nvs)
            nvs_flash_deinit();
        if (events)
            vEventGroupDelete(events);
    }
    static void event(void *arg, esp_event_base_t base, int32_t id, void *) {
        auto &self = *static_cast<Station *>(arg);
        if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
            xEventGroupSetBits(self.events, disconnected);
        if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
            xEventGroupSetBits(self.events, connected);
    }
};
Result<void> sdkError() {
    return Error{ErrorCode::io, "Wi-Fi station initialization/connection failed; no recovery attempted"};
}
} // namespace
Result<void> runCommunicationHost(const NetworkOptions &options) {
    if (options.ssid.empty() || options.ssid.size() > 32 || options.password.empty() ||
        options.password.size() > 63 || !options.port || !transport::privateIpv4(options.pc_ipv4))
        return Error{ErrorCode::invalid_input,
                     "Private PC address and explicit Wi-Fi configuration required; networking not started"};
    Station station;
    // Never erase existing NVS to recover from an initialization failure.
    if (nvs_flash_init() != ESP_OK)
        return sdkError();
    station.nvs = true;
    if (esp_netif_init() != ESP_OK)
        return sdkError();
    station.network = true;
    if (esp_event_loop_create_default() != ESP_OK)
        return sdkError();
    station.loop = true;
    station.events = xEventGroupCreate();
    if (!station.events)
        return Error{ErrorCode::resource_limit, "Wi-Fi event storage unavailable"};
    station.netif = esp_netif_create_default_wifi_sta();
    if (!station.netif)
        return sdkError();
    wifi_init_config_t initialization = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&initialization) != ESP_OK)
        return sdkError();
    station.wifi = true;
    if (esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, Station::event, &station,
                                            &station.wifi_handler) != ESP_OK ||
        esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, Station::event, &station,
                                            &station.ip_handler) != ESP_OK)
        return sdkError();
    wifi_config_t config{};
    std::memcpy(config.sta.ssid, options.ssid.data(), options.ssid.size());
    std::memcpy(config.sta.password, options.password.data(), options.password.size());
    config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    // RAM storage prevents this application from persisting credentials to NVS.
    if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK || esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_STA, &config) != ESP_OK || esp_wifi_start() != ESP_OK)
        return sdkError();
    station.started = true;
    if (esp_wifi_connect() != ESP_OK)
        return sdkError();
    auto bits =
        xEventGroupWaitBits(station.events, connected | disconnected, pdFALSE, pdFALSE, pdMS_TO_TICKS(20000));
    if (!(bits & connected) || (bits & disconnected))
        return sdkError();
    auto connection = transport::TcpSocket::connect(options.pc_ipv4, options.port);
    if (auto *error = std::get_if<Error>(&connection))
        return *error;
    auto socket = std::get<transport::TcpSocket>(std::move(connection));
    return transport::serveAllocator(socket,deviceTrace(options.pc_ipv4,options.port));
}
} // namespace smartelevator::esp32_platform
