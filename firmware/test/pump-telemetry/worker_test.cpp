#include <Arduino.h>
#include <WiFi.h>
#include <freertos/queue.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "network/DeviceConfigurationMailbox.h"
#include "network/TelemetryHttp.h"
#include "network/TelemetryPublisher.h"
#include "telemetry/SensorSnapshot.h"

namespace {
using Pump = PumpTelemetryState;
enum class Delay { None, Connect, InFlightFailure };
constexpr SensorFreshnessLimits freshness{5000, 6000, 3000};

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1); \
    } \
} while (false)

struct SerialOutput : Print {
    size_t write(uint8_t byte) override { output += static_cast<char>(byte); return 1; }
    std::string output;
} serialOutput;

struct Queue {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<unsigned char> bytes;
    bool ready = false;
} pendingQueue, reportQueue;
unsigned createdQueues = 0;
unsigned pendingVisits = 0;
bool permitRead = false, stopWorker = false;
struct StopWorker {};
std::thread worker;

std::atomic<uint32_t> nowMs{0};
std::atomic<bool> connected{true};
std::atomic<Delay> delay{Delay::None};
std::mutex transportMutex;
std::condition_variable transportChanged;
bool transportWaiting = false, releaseTransport = false;
std::vector<std::string> transmitted;
SensorSnapshotStore sensors;

template <typename Predicate>
void waitFor(std::condition_variable& signal, std::unique_lock<std::mutex>& lock, Predicate predicate) {
    CHECK(signal.wait_for(lock, std::chrono::seconds(5), predicate));
}

unsigned permitNextRead() {
    std::lock_guard<std::mutex> lock(pendingQueue.mutex);
    CHECK(pendingQueue.ready && !permitRead);
    permitRead = true;
    pendingQueue.changed.notify_all();
    return pendingVisits + 1;
}

void awaitWorker(unsigned visit) {
    std::unique_lock<std::mutex> lock(pendingQueue.mutex);
    waitFor(pendingQueue.changed, lock, [&] { return pendingVisits >= visit; });
}

void consume() { awaitWorker(permitNextRead()); }

unsigned pauseNextPost(Delay phase) {
    {
        std::lock_guard<std::mutex> lock(transportMutex);
        transportWaiting = releaseTransport = false;
    }
    delay.store(phase);
    const unsigned visit = permitNextRead();
    std::unique_lock<std::mutex> lock(transportMutex);
    waitFor(transportChanged, lock, [] { return transportWaiting; });
    return visit;
}

void resumePost(unsigned visit) {
    {
        std::lock_guard<std::mutex> lock(transportMutex);
        releaseTransport = true;
        delay.store(Delay::None);
        transportChanged.notify_all();
    }
    awaitWorker(visit);
}

void blockTransport() {
    std::unique_lock<std::mutex> lock(transportMutex);
    transportWaiting = true;
    transportChanged.notify_all();
    waitFor(transportChanged, lock, [] { return releaseTransport; });
}

void publish(uint32_t now, Pump pump, int raw) {
    nowMs.store(now);
    sensors.record(SoilMoistureSensor::Reading{raw, 50, true}, now);
    TelemetryPublisher::submit(sensors.capture(now, freshness, pump));
}

void expectSent(size_t count, const char* stateAndSource, const char* raw) {
    std::lock_guard<std::mutex> lock(transportMutex);
    CHECK(transmitted.size() == count);
    CHECK(transmitted.back().find(stateAndSource) != std::string::npos);
    CHECK(transmitted.back().find(raw) != std::string::npos);
}
}

Print& Serial = serialOutput;
Connection WiFi;
int Connection::status() const { return connected.load() ? WL_CONNECTED : 0; }
uint32_t millis() { return nowMs.load(); }
void configTime(int, int, const char*) { CHECK(false); }

void Print::print(const char* text) { while (*text) write(*text++); }
void Print::print(char byte) { write(byte); }
void Print::println(const char* text) { print(text); print("\r\n"); }
void Print::printf(const char* format, ...) {
    char buffer[256];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    print(buffer);
}

QueueHandle_t xQueueCreate(unsigned length, unsigned itemSize) {
    CHECK(length == 1 && createdQueues < 2);
    Queue& queue = createdQueues++ == 0 ? pendingQueue : reportQueue;
    queue.bytes.resize(itemSize);
    return &queue;
}

int xQueueReceive(QueueHandle_t handle, void* item, unsigned timeout) {
    auto& queue = *static_cast<Queue*>(handle);
    std::unique_lock<std::mutex> lock(queue.mutex);
    if (&queue == &pendingQueue) {
        CHECK(timeout == portMAX_DELAY);
        ++pendingVisits;
        queue.changed.notify_all();
        waitFor(queue.changed, lock, [&] { return stopWorker || (queue.ready && permitRead); });
        if (stopWorker) throw StopWorker{};
        permitRead = false;
    }
    if (!queue.ready) return 0;
    std::memcpy(item, queue.bytes.data(), queue.bytes.size());
    queue.ready = false;
    return pdTRUE;
}

int xQueueOverwrite(QueueHandle_t handle, const void* item) {
    auto& queue = *static_cast<Queue*>(handle);
    std::lock_guard<std::mutex> lock(queue.mutex);
    std::memcpy(queue.bytes.data(), item, queue.bytes.size());
    queue.ready = true;
    queue.changed.notify_all();
    return pdTRUE;
}

void vQueueDelete(QueueHandle_t) { CHECK(false); }

int xTaskCreatePinnedToCore(void (*entry)(void*), const char*, unsigned, void*, int, void*, int) {
    worker = std::thread([entry] {
        try {
            entry(nullptr);
        } catch (const StopWorker&) {
        }
    });
    return pdPASS;
}

bool validTelemetryEndpoint(const TelemetryEndpoint& endpoint) {
    return std::strcmp(endpoint.host, "fixture.invalid") == 0 && !endpoint.https;
}

TelemetryResult postTelemetry(const TelemetryEndpoint&, const char* body, size_t length,
                              TelemetryDispatchGuard dispatch) {
    const Delay phase = delay.load();
    if (phase == Delay::Connect) blockTransport();
    if (!dispatch.current()) return {TelemetryOutcome::Superseded, 0, 0};
    {
        std::lock_guard<std::mutex> lock(transportMutex);
        transmitted.emplace_back(body, length);
    }
    if (phase == Delay::InFlightFailure) {
        blockTransport();
        return {TelemetryOutcome::NetworkError, 0, 0};
    }
    DeviceApi::Configuration config;
    config.startThresholdPercent = 42;
    return {TelemetryOutcome::Success, 200, 0, &config};
}

int main() {
    CHECK(TelemetryPublisher::begin() == TelemetryPublisher::Startup::Ready);
    awaitWorker(1);

    publish(10, Pump::RunningAuto, 2101);
    publish(20, Pump::Cooldown, 2102);
    consume();
    expectSent(1, R"("pumpState":"COOLDOWN","pumpSource":null)", R"("soilRaw":2102)");

    publish(30, Pump::RunningManual, 2103);
    auto visit = pauseNextPost(Delay::Connect);
    publish(40, Pump::Fault, 2104);
    resumePost(visit);
    expectSent(1, R"("pumpState":"COOLDOWN","pumpSource":null)", R"("soilRaw":2102)");
    consume();
    expectSent(2, R"("pumpState":"FAULT","pumpSource":null)", R"("soilRaw":2104)");

    // A new run with the same source still supersedes the earlier run.
    publish(45, Pump::RunningAuto, 2105);
    visit = pauseNextPost(Delay::Connect);
    publish(46, Pump::Cooldown, 2106);
    publish(47, Pump::RunningAuto, 2107);
    resumePost(visit);
    expectSent(2, R"("pumpState":"FAULT","pumpSource":null)", R"("soilRaw":2104)");
    consume();
    expectSent(3, R"("pumpState":"RUNNING","pumpSource":"AUTO")", R"("soilRaw":2107)");

    publish(100, Pump::RunningManual, 2108);
    visit = pauseNextPost(Delay::InFlightFailure);
    expectSent(4, R"("pumpState":"RUNNING","pumpSource":"MANUAL")", R"("soilRaw":2108)");
    publish(200, Pump::Cooldown, 2109);
    resumePost(visit);
    TelemetryPublisher::report();
    CHECK(serialOutput.output.find("minimum retry ms=20000") != std::string::npos);
    consume();
    expectSent(4, R"("pumpState":"RUNNING","pumpSource":"MANUAL")", R"("soilRaw":2108)");
    publish(20199, Pump::Idle, 2110);
    consume();
    expectSent(4, R"("pumpState":"RUNNING","pumpSource":"MANUAL")", R"("soilRaw":2108)");
    publish(20200, Pump::Idle, 2111);
    consume();
    expectSent(5, R"("pumpState":"IDLE","pumpSource":null)", R"("soilRaw":2111)");

    connected.store(false);
    publish(30000, Pump::RunningAuto, 2112);
    consume();
    connected.store(true);
    publish(30001, Pump::Fault, 2113);
    nowMs.store(31001);
    consume();
    expectSent(5, R"("pumpState":"IDLE","pumpSource":null)", R"("soilRaw":2111)");
    publish(40000, Pump::Fault, 2114);
    consume();
    expectSent(6, R"("pumpState":"FAULT","pumpSource":null)", R"("soilRaw":2114)");

    DeviceApi::Configuration config;
    CHECK(DeviceApi::configurationMailbox().take(config) && config.startThresholdPercent == 42);
    {
        std::lock_guard<std::mutex> lock(pendingQueue.mutex);
        stopWorker = true;
        pendingQueue.changed.notify_all();
    }
    worker.join();
    std::puts("PASS: concurrent overwrite/coalescing, pre-dispatch supersession, in-flight failure and fresh recovery.");
}
