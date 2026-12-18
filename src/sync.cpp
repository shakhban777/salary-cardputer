#include "sync.h"
#include "rates.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <mbedtls/platform_util.h>

namespace {
extern const char root[] asm("_binary_isrg_root_x1_pem_start");
constexpr char endpoint[] = "https://dollar.getfrontio.ru/getYearDollarRate";
QueueHandle_t results = nullptr;
Network credentials;

int fetch(SyncResult& result) {
    WiFi.persistent(false);
    if (!WiFi.mode(WIFI_STA)) return NoWifi;
    WiFi.setAutoReconnect(false);
    WiFi.setSleep(false);
    WiFi.begin(credentials.ssid, credentials.password);
    for (int i = 0; i < 60 && WiFi.status() != WL_CONNECTED; ++i) delay(200);
    if (WiFi.status() != WL_CONNECTED) return NoWifi;

    configTime(3 * 3600, 0, "pool.ntp.org", "time.google.com");

    WiFiClientSecure client;
    client.setCACert(root);
    client.setHandshakeTimeout(12);
    HTTPClient http;
    http.setConnectTimeout(12000);
    http.setTimeout(15000);
    if (!http.begin(client, endpoint)) return BadData;
    // The rates API rejects requests without a whitelisted Origin.
    http.addHeader("Origin", "https://expect-salary.web.app");
    const char* headers[] = {"Date"};
    http.collectHeaders(headers, 1);
    int code = http.GET();
    if (code != HTTP_CODE_OK) return code;
    // Express sends Content-Length for this small JSON response.
    int size = http.getSize();
    if (size <= 0 || size > 4096) return BadData;
    String body = http.getString();
    // NTP runs alongside HTTPS. The verified rates response can also supply the date
    // on networks that block UDP/123. Never accept a history without a known month.
    tm now{};
    if ((!getLocalTime(&now, 100) || now.tm_year < 124) &&
        !salary::parseServerDate(http.header("Date").c_str(), now) &&
        (!getLocalTime(&now, 5000) || now.tm_year < 124)) return NoClock;
    int year = 1900 + now.tm_year, month = now.tm_mon + 1;
    if (body.length() != size ||
        !salary::parseRates(body.c_str(), salary::monthKey(year, month), result.history)) {
        return BadData;
    }
    result.date = year * 10000 + month * 100 + now.tm_mday;
    return HTTP_CODE_OK;
}

void worker(void*) {
    SyncResult result;
    result.status = fetch(result);
    // Always release the driver for the next scan, even if disconnect fails.
    WiFi.disconnect();
    WiFi.mode(WIFI_OFF);
    mbedtls_platform_zeroize(&credentials, sizeof(credentials));
    xQueueSend(results, &result, portMAX_DELAY);
    vTaskDelete(nullptr);
}
}

bool startSync(const Network& network) {
    if (!results) results = xQueueCreate(1, sizeof(SyncResult));
    if (!results) return false;
    credentials = network;
    if (xTaskCreate(worker, "rates", 12288, nullptr, 1, nullptr) == pdPASS) return true;
    mbedtls_platform_zeroize(&credentials, sizeof(credentials));
    return false;
}

bool pollSync(SyncResult& result) {
    return results && xQueueReceive(results, &result, 0) == pdTRUE;
}
