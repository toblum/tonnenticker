#ifdef TONNENTICKER_DEV

#include "memory_probe.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include <algorithm>
#include <atomic>
#include <memory>

namespace tonnenticker {

namespace {

constexpr uint32_t kUsable = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

std::atomic<size_t> lowest_free_memory{SIZE_MAX};
std::atomic<size_t> lowest_largest_block{SIZE_MAX};

void watch(void*) {
    for (;;) {
        lowest_free_memory = std::min(lowest_free_memory.load(), free_memory());
        lowest_largest_block = std::min(lowest_largest_block.load(), largest_free_block());
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

std::unique_ptr<WebServer> web_server;
std::unique_ptr<DNSServer> dns_server;

void show_networks() {
    lv_obj_t* networks = lv_obj_create(lv_layer_top());
    lv_obj_set_size(networks, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(networks, LV_FLEX_FLOW_COLUMN);
    for (int i = 1; i <= 20; ++i) {
        lv_obj_t* network = lv_button_create(networks);
        lv_obj_set_width(network, LV_PCT(100));
        lv_label_set_text_fmt(lv_label_create(network), "Example network %d", i);
    }
}

void show_form() {
    lv_obj_t* input = lv_textarea_create(lv_layer_top());
    lv_textarea_set_one_line(input, true);
    lv_obj_set_width(input, LV_PCT(100));
    lv_obj_t* keyboard = lv_keyboard_create(lv_layer_top());
    lv_keyboard_set_textarea(keyboard, input);
}

}  // namespace

size_t free_memory() { return heap_caps_get_free_size(kUsable); }
size_t largest_free_block() { return heap_caps_get_largest_free_block(kUsable); }

void MemoryProbe::restart() {
    // Static, so the measurement does not change what it measures
    static StackType_t stack[1536];
    static StaticTask_t task;
    static bool running = false;
    lowest_free_memory = SIZE_MAX;
    lowest_largest_block = SIZE_MAX;
    if (running) return;
    running = true;
    xTaskCreateStaticPinnedToCore(watch, "memory", sizeof stack, nullptr, 5, stack, &task, 0);
}

size_t MemoryProbe::lowest_free() { return lowest_free_memory; }
size_t MemoryProbe::lowest_block() { return lowest_largest_block; }

std::string SetupLoad::start() {
    static std::string costs;
    if (web_server) return costs;
    size_t before = free_memory();
    const auto note = [&](const char* part) {
        delay(300);  // some of it starts in the background
        costs += std::string(part) + "=" +
                 std::to_string(static_cast<int>(before) - static_cast<int>(free_memory())) + " ";
        before = free_memory();
    };
    show_networks();
    note("list");
    lv_obj_clean(lv_layer_top());
    before = free_memory();
    show_form();
    note("form");
    const std::string password = "test" + std::to_string(100000000 + esp_random() % 900000000);
    WiFi.softAP("Tonnenticker-Test", password.c_str());
    note("access_point");
    MDNS.begin("tonnenticker");
    note("mdns");
    dns_server = std::make_unique<DNSServer>();
    dns_server->start();
    web_server = std::make_unique<WebServer>(80);
    web_server->onNotFound([] {
        web_server->send(200, "text/html", String("<p>Tonnenticker</p>") + millis());
    });
    web_server->begin();
    note("servers");
    return costs;
}

void SetupLoad::update() {
    if (web_server) web_server->handleClient();
}

}  // namespace tonnenticker

#endif
