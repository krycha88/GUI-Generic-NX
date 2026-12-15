// SPDX-FileCopyrightText: 2026 OpenAI
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../src/src/lua/lua_vm.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <initializer_list>

using namespace NxLua;

namespace {
uint32_t timeMs = 0;
size_t blocks = 0;
uint32_t clockMs() { return timeMs; }

void *allocate(void *ptr, size_t size) {
  if (!size) {
    if (ptr) --blocks;
    free(ptr);
    return nullptr;
  }
  const bool fresh = !ptr;
  auto *result = realloc(ptr, size);
  if (result && fresh) ++blocks;
  return result;
}

void loadFile(Vm &vm, const char *path) {
  auto *file = fopen(path, "rb");
  assert(file);
  char source[InternalLimits.sourceBytes + 1];
  const auto size = fread(source, 1, sizeof(source), file);
  fclose(file);
  if (!vm.load(source, size)) {
    fprintf(stderr, "%s: %s\n", path, vm.error());
    abort();
  }
}

void current() {
  Vm vm(clockMs, allocate, true);
  loadFile(vm, "examples/lua/a-current.lua");
  Sample sample{1, 2, Field::Current, 1, true, 0};
  for (double value : {0.0, 9.99, 10.00, 10.01}) {
    sample.value = value;
    assert(vm.step(&sample, 1));
    assert(!strcmp(vm.decisions()[0].result, value > 10 ? "trip" : "allow"));
  }
  sample.phase = 2;
  assert(vm.step(&sample, 1));
  assert(!strcmp(vm.decisions()[0].result, "fault"));
  sample.phase = 1;
  sample.valid = false;
  assert(vm.step(&sample, 1));
  assert(!strcmp(vm.decisions()[0].result, "fault"));
  assert(vm.step(nullptr, 0));
  assert(!strcmp(vm.decisions()[0].result, "fault"));
}

void combined() {
  Vm vm(clockMs, allocate, true);
  loadFile(vm, "examples/lua/b-combined.lua");
  Sample samples[] = {
    {1, 2, Field::Power, 1, true, 1800},
    {1, 3, Field::Temperature, 0, true, 69.99},
    {1, 4, Field::Open, 0, true, 0},
  };
  assert(vm.step(samples, 3));
  assert(!strcmp(vm.decisions()[0].result, "allow"));
  samples[2].value = 1;
  assert(vm.step(samples, 3));
  assert(!strcmp(vm.decisions()[0].result, "block"));
  samples[0].value = 1800.01;
  assert(vm.step(samples, 3));
  assert(!strcmp(vm.decisions()[0].result, "trip"));
  samples[2].value = 0;
  samples[1].value = 70;
  assert(vm.step(samples, 3));
  assert(!strcmp(vm.decisions()[0].result, "trip"));
  samples[2].valid = false;
  assert(vm.step(samples, 3));
  assert(!strcmp(vm.decisions()[0].result, "fault"));
}

void timer(bool cancel) {
  Vm vm(clockMs, allocate);
  loadFile(vm, "examples/lua/c-delay.lua");
  Sample samples[] = {
    {1, 1, Field::State, 0, true, 1},
    {1, 2, Field::Humidity, 0, true, 56},
  };
  Action actions[MaxActions]{};
  const uint32_t start = UINT32_MAX - 10000;
  timeMs = start;
  assert(vm.step(samples, 2));
  timeMs = start + 19999;
  samples[1].value = 57;
  if (cancel) samples[1].valid = false;
  assert(vm.step(samples, 2));
  assert(vm.takeActions(actions) == 0);
  timeMs = start + 20000;
  assert(vm.step(samples, 2));
  assert(vm.takeActions(actions) == (cancel ? 0 : 1));
  if (!cancel) assert(actions[0].channel == 3 && actions[0].on);
  timeMs = start + 40000;
  assert(vm.step(samples, 2));
  assert(vm.takeActions(actions) == 0);
}

void expectLoadFailure(const char *source, const char *message) {
  Vm vm(clockMs, allocate);
  assert(!vm.load(source, strlen(source)));
  if (!strstr(vm.error(), message)) {
    fprintf(stderr, "Expected '%s' in Lua error '%s' for '%s'\n", message, vm.error(), source);
    abort();
  }
  assert(vm.peak() <= InternalLimits.vmBytes);
}

void failures() {
  expectLoadFailure("local = 0", "NX");
  expectLoadFailure("\x1bLua", "binary");
  expectLoadFailure("while true do end", "budget");
  expectLoadFailure("local function f() return 1+f() end f()", "");
  expectLoadFailure("local t = {} for i=1,100000 do t[i]={i} end", "memory");
  expectLoadFailure("io.open('x')", "nil");
  expectLoadFailure("pcall(function() end)", "nil");
  expectLoadFailure("nx.action('x', 'on')", "outside");
  expectLoadFailure("nx.bind('o', 1, 1) nx.protect('o', {'o'}, function() end)", "simulation");
  char nested[160] = "local x = ";
  memset(nested + 10, '(', 64);
  nested[74] = '1';
  memset(nested + 75, ')', 64);
  expectLoadFailure(nested, "stack");
  Vm vm(clockMs, allocate, true);
  const char code[] =
      "nx.bind('o', 1, 1, true) "
      "nx.protect('o', {'o'}, function() nx.action('o', 'on') end)";
  assert(vm.load(code, sizeof(code) - 1));
  assert(!vm.step(nullptr, 0));
  assert(strstr(vm.error(), "outside"));
  Action actions[MaxActions]{};
  assert(vm.takeActions(actions) == 0);
}

void profiles() {
  char source[InternalLimits.sourceBytes + 1];
  memset(source, ' ', sizeof(source));
  Vm internal(clockMs, allocate);
  assert(!internal.load(source, sizeof(source)));
  Vm external(clockMs, allocate, false, nullptr, ExternalLimits);
  assert(external.load(source, sizeof(source)));
  assert(external.peak() <= ExternalLimits.vmBytes);
}

void dimmerRelay() {
  Vm vm(clockMs, allocate);
  loadFile(vm, "examples/lua/f-dimmer-relay.lua");
  assert(vm.bindingCount() == 8);
  Sample samples[8]{};
  for (uint8_t i = 0; i < 8; ++i)
    samples[i] = {1, static_cast<uint8_t>(i + 1), Field::State, 0, true, 0};
  Action actions[MaxActions]{};
  auto step = [&](size_t expected, bool applied = true) {
    assert(vm.step(samples, 8));
    assert(vm.takeActions(actions) == expected);
    if (expected) {
      assert(actions[0].channel == 8);
      if (applied) samples[7].value = actions[0].on;
    }
  };
  samples[0].value = 1;
  step(1, false);
  assert(actions[0].on);
  samples[2].value = samples[5].value = samples[6].value = 1;
  step(1);
  assert(actions[0].on);
  samples[2].value = samples[5].value = samples[6].value = 0;
  step(0);
  samples[0].value = 0;
  step(1, false);
  assert(!actions[0].on);
  samples[0].valid = false;
  step(0);
  samples[0].valid = true;
  step(1);
  assert(!actions[0].on);
  samples[6].value = 1;
  step(1);
  assert(actions[0].on);
  samples[6].valid = false;
  step(0);
  samples[6].value = 0;
  samples[6].valid = true;
  step(1);
  assert(!actions[0].on);
}

void actionQueue() {
  Vm vm(clockMs, allocate);
  const char code[] =
      "nx.bind('o', 7, 404, true) "
      "nx.on_start(function() "
      "for i=1,5 do if not nx.action('o', 'on') then nx.log('full') end end "
      "end)";
  assert(vm.load(code, sizeof(code) - 1));
  assert(vm.step(nullptr, 0));
  Action actions[MaxActions]{};
  assert(vm.takeActions(actions) == MaxActions);
  for (const auto &action : actions)
    assert(action.channel == 7 && action.identity == 404 && action.on);
  assert(!strcmp(vm.lastLog(), "full"));
  assert(vm.takeActions(actions) == 0);
}

void notificationQueue() {
  for (bool simulation : {false, true}) {
    Vm vm(clockMs, allocate, simulation);
    const char code[] =
        "nx.on_start(function() "
        "if nx.notify('SUPLA', 'Ready') and not nx.notify('Second', 'Ignored') then "
        "nx.log('queued') end end)";
    assert(vm.load(code, sizeof(code) - 1));
    timeMs = 42;
    assert(vm.step(nullptr, 0));
    PushNotification notification{};
    vm.takeNotification(notification);
    assert(notification.requestedAt == 42);
    assert(!strcmp(notification.title, "SUPLA"));
    assert(!strcmp(notification.message, "Ready"));
    assert(!strcmp(vm.lastLog(), "queued"));
    vm.takeNotification(notification);
    assert(!notification.title[0]);
  }

  expectLoadFailure("nx.notify('SUPLA', 'Early')", "outside");
  Vm vm(clockMs, allocate);
  const char code[] =
      "nx.on_start(function() nx.notify('SUPLA', 'Queued'); nx.notify('', 'Bad') end)";
  assert(vm.load(code, sizeof(code) - 1));
  assert(!vm.step(nullptr, 0));
  PushNotification notification{};
  vm.takeNotification(notification);
  assert(!notification.title[0]);
}
}  // namespace

int main() {
  current();
  combined();
  timer(false);
  timer(true);
  failures();
  profiles();
  dimmerRelay();
  actionQueue();
  notificationQueue();
  assert(blocks == 0);
  for (int i = 0; i < 100; ++i) {
    timer(false);
    assert(blocks == 0);
  }
  puts("Lua A-C, isolation, memory limit, timers and 100 VM recreations passed");
}
