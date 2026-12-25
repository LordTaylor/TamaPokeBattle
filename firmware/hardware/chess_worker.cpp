#include "chess_worker.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <new>

namespace {
constexpr uint32_t STACK_BYTES = 12288;
constexpr uint32_t GO = 1, QUIT = 2;
uint32_t clockMs() { return millis(); }
void breathe() { vTaskDelay(1); }  // the idle task must run too, it feeds the watchdog
}

struct ChessWorker::Shared {
  enum State : uint8_t { Idle, Running, Done };
  chess::Search search;
  chess::SearchRequest request;
  chess::SearchResult result;
  std::atomic<uint8_t> state{Idle};  // request and result change hands with it
  std::atomic<uint32_t> took{0};
  TaskHandle_t handle = nullptr;
};

void ChessWorker::destroy(Shared *s) {
  s->~Shared();
  heap_caps_free(s);
}

void ChessWorker::task(void *arg) {
  Shared *s = static_cast<Shared *>(arg);
  chess::SearchHooks hooks;
  hooks.millis = clockMs;
  hooks.pause = breathe;
  for (;;) {
    uint32_t bits = 0;
    xTaskNotifyWait(0, UINT32_MAX, &bits, portMAX_DELAY);
    if (bits & QUIT) break;
    const uint32_t from = millis();
    s->result = s->search.run(s->request, hooks);
    s->took = millis() - from;
    s->state = Shared::Done;
  }
  destroy(s);  // nobody else holds it after QUIT
  vTaskDelete(nullptr);
}

bool ChessWorker::begin() {
  if (shared) return true;
  // The engine is much quicker in internal memory, but the stack has to be there, so it may have to give way.
  return beginIn(MALLOC_CAP_INTERNAL) || beginIn(MALLOC_CAP_SPIRAM);
}

bool ChessWorker::beginIn(uint32_t memory) {
  void *room = heap_caps_malloc(sizeof(Shared), memory | MALLOC_CAP_8BIT);
  if (!room) return false;
  shared = new (room) Shared;
  if (xTaskCreatePinnedToCore(task, "chess", STACK_BYTES, shared, 1, &shared->handle, 0) == pdPASS) return true;
  destroy(shared);
  shared = nullptr;
  return false;
}

void ChessWorker::end() {
  if (!shared) return;
  shared->search.cancel(ticket);
  const TaskHandle_t handle = shared->handle;
  shared = nullptr;
  xTaskNotify(handle, QUIT, eSetBits);  // must stay last: the task may be gone right after
}

bool ChessWorker::idle() const { return shared && shared->state == Shared::Idle; }

void ChessWorker::submit(const chess::SearchRequest &request) {
  if (!idle()) return;
  shared->request = request;
  ticket = request.ticket;
  shared->state = Shared::Running;
  xTaskNotify(shared->handle, GO, eSetBits);
}

bool ChessWorker::poll(chess::SearchResult &result) {
  if (!shared || shared->state != Shared::Done) return false;
  result = shared->result;
  shared->state = Shared::Idle;
  return true;
}

uint32_t ChessWorker::lastMillis() const { return shared ? shared->took.load() : 0; }
uint32_t ChessWorker::freeStack() const { return shared ? uxTaskGetStackHighWaterMark(shared->handle) : 0; }
