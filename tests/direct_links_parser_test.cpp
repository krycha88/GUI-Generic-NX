// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cassert>
#include "../src/src/sensor/direct_links_parser.h"

static bool parse(const char *json, DirectLinks::Type type) {
  DirectLinks::Parser parser(type);
  for (; *json; ++json) if (!parser.feed(*json)) return false;
  return parser.finish(type);
}

int main() {
  const char *threePhases = R"({"connected":true,"phases":[{"voltage":230},{"voltage":0},{"voltage":0}]})";
  const char *unusedPhases = R"({"connected":true,"phases":[{"voltage":230},{"voltage":null},{"voltage":null}]})";
  assert(parse(threePhases, DirectLinks::Meter1));
  assert(parse(threePhases, DirectLinks::Meter3));
  assert(parse(unusedPhases, DirectLinks::Meter1));
  assert(!parse(unusedPhases, DirectLinks::Meter3));
  assert(parse(R"({"connected":true,"phases":[{"voltage":230}]})", DirectLinks::Meter1));
  assert(!parse(R"({"connected":true,"phases":[{"voltage":null}]})", DirectLinks::Meter1));
  assert(!parse(R"({"connected":true,"phases":[]})", DirectLinks::Meter1));
  assert(!parse(R"({"connected":true,"phases":[{"voltage":-1}]})", DirectLinks::Meter1));
  const char *impulse = R"({"connected":true,"counter":1894,"impulsesPerUnit":1000,"calculatedValue":1.894,"unit":"m\u00b3"})";
  DirectLinks::Parser parser(DirectLinks::ImpulseCounter);
  for (const char *p = impulse; *p; ++p) assert(parser.feed(*p));
  assert(parser.finish(DirectLinks::ImpulseCounter));
  assert(parser.calculatedValue > 1.8939 && parser.calculatedValue < 1.8941);
  assert(parser.hasUnit() && !strcmp(parser.unit, "m\xC2\xB3"));
  const char *measurement = R"({"connected":true,"value":3753.29,"unit":"kWh"})";
  DirectLinks::Parser general(DirectLinks::GeneralMeasurement);
  for (const char *p = measurement; *p; ++p) assert(general.feed(*p));
  assert(general.finish(DirectLinks::GeneralMeasurement));
  assert(general.hasUnit() && !strcmp(general.unit, "kWh"));
  DirectLinks::Parser missing(DirectLinks::GeneralMeasurement);
  for (const char *p = R"({"connected":true,"value":1})"; *p; ++p) assert(missing.feed(*p));
  assert(missing.finish(DirectLinks::GeneralMeasurement) && !missing.hasUnit());
  assert(parse(R"({"connected":true,"value":1,"unit":null})", DirectLinks::GeneralMeasurement));
  assert(parse(R"({"connected":true,"value":1,"unit":""})", DirectLinks::GeneralMeasurement));
  assert(!parse(R"({"connected":true,"value":1,"unit":"a","unit":"b"})", DirectLinks::GeneralMeasurement));
  assert(!parse(R"({"connected":true,"value":1,"unit":42})", DirectLinks::GeneralMeasurement));
  assert(!parse(R"({"connected":true,"value":1,"unit":{}})", DirectLinks::GeneralMeasurement));
  assert(!parse(R"({"connected":true,"value":1,"unit":"123456789012345"})", DirectLinks::GeneralMeasurement));
  assert(!parse(R"({"connected":true,"counter":1894})", DirectLinks::ImpulseCounter));
  assert(!parse(R"({"connected":true,"calculatedValue":null})", DirectLinks::ImpulseCounter));
  assert(!parse(R"({"connected":true,"calculatedValue":"1.894"})", DirectLinks::ImpulseCounter));
  assert(!parse(R"({"connected":true,"calculatedValue":1e999})", DirectLinks::ImpulseCounter));
  assert(parse(R"({"connected":true,"value":-3.5})", DirectLinks::GeneralMeasurement));
  assert(parse(R"({"connected":true,"value":1,"calculatedValue":"ignored"})", DirectLinks::GeneralMeasurement));
}
