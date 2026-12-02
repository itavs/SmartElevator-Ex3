#include "allocation_fixture.hpp"
#include "communication_host.hpp"
#include "sdkconfig.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <exception>
#include <limits>

static_assert(__cplusplus==201703L,"Build the embedded diagnostic as C++17");
static_assert(sizeof(double)==8&&std::numeric_limits<double>::is_iec559,"Require IEEE binary64 double");
#ifndef __EXCEPTIONS
#error The unchanged allocation core requires enabled exceptions
#endif
#ifdef __GXX_RTTI
#error RTTI is unnecessary for this diagnostic
#endif
extern "C" void app_main() {
#if !CONFIG_SMART_ELEVATOR_DIAGNOSTIC
    try {
        auto result=smartelevator::esp32_platform::runCommunicationHost({CONFIG_SMART_ELEVATOR_WIFI_SSID,
            CONFIG_SMART_ELEVATOR_WIFI_PASSWORD,CONFIG_SMART_ELEVATOR_PC_IPV4,CONFIG_SMART_ELEVATOR_PC_PORT});
        if(auto* error=std::get_if<smartelevator::Error>(&result))ESP_LOGE("allocation_transport","Session stopped code=%d: %s",int(error->code),error->message.c_str());
        else ESP_LOGI("allocation_transport","Session closed normally");
    }catch(...){ESP_LOGE("allocation_transport","Terminal exception; no recovery attempted");}
#else
    constexpr const char* tag="allocation_fixture";
    // These become actual measurements only if this application runs on a device.
    ESP_LOGI(tag,"SDK %s; C++=%ld; diagnostic limits: 4 cars, 64 queue/history, 8192 text bytes, 128 floor entries",
             esp_get_idf_version(),static_cast<long>(__cplusplus));
    ESP_LOGI(tag,"Type sizes: Core=%u Config=%u State=%u Request=%u Response=%u",
             unsigned(sizeof(smartelevator::AllocationEngine)),unsigned(sizeof(smartelevator::SimulationConfig)),
             unsigned(sizeof(smartelevator::ElevatorState)),unsigned(sizeof(smartelevator::OnlineRequest)),unsigned(sizeof(smartelevator::Response)));
    try {
        auto result=smartelevator::embedded_fixture::exercise();
        if(auto* error=std::get_if<smartelevator::Error>(&result))ESP_LOGE(tag,"FAIL code=%d: %s",int(error->code),error->message.c_str());
        else {const auto& response=std::get<smartelevator::Response>(result);ESP_LOGI(tag,"PASS real allocation and exact replay: request=%s elevator=%s",response.request_id.c_str(),response.elevator_id.c_str());}
    }catch(const std::exception& error){ESP_LOGE(tag,"FAIL uncaught exception: %s",error.what());}
    catch(...){ESP_LOGE(tag,"FAIL unknown exception");}
    ESP_LOGI(tag,"Internal heap free=%u minimum=%u largest=%u; main stack high-water=%u bytes (runtime only)",
             unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),
             unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),
             unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),
             unsigned(uxTaskGetStackHighWaterMark(nullptr)));
#endif
}
