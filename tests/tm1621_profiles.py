# SPDX-FileCopyrightText: 2026 krycha88
# SPDX-License-Identifier: GPL-3.0-or-later

import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
profiles = {p["NAME"]: p for p in json.loads((root / "template_boards.json").read_text(encoding="utf-8"))}
slots = [0, 1, 2, 3, 4, 5, 9, 10, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21,
         22, 23, 24, 25, 26, 27, 6, 7, 8, 11, 32, 33, 34, 35, 36, 37, 38, 39]

def assigned(name):
    profile = profiles[name]
    assert profile["ARCH"] == "ESP32" and len(profile["GPIO"]) == len(slots)
    return {pin: role for pin, role in zip(slots, profile["GPIO"]) if role}

thermometer = assigned("Sonoff THR316D (WTS01)")
assert thermometer[25] == 60012 and thermometer[27] == 60013
assert assigned("Sonoff THR316D (WTS01 and LCD)") == {
    **thermometer, 17: 9184, 18: 9216, 23: 9248, 5: 9280}
assert assigned("Sonoff POW Elite (POWR316D)") == {
    0: 32, 5: 576, 13: 224, 14: 9280, 16: 3104, 18: 320, 25: 9184, 26: 9248, 27: 9216}

mapping = (root / "src/src/template/template_board.cpp").read_text(encoding="utf-8")
ids = (root / "src/src/template/tasmota_functions.h").read_text(encoding="utf-8")
for role, code in (("CS", 9184), ("WR", 9216), ("RD", 9248), ("DAT", 9280)):
    name = "NewTm1621" + role.title()
    assert re.search(rf"\b{name}\s*=\s*{code}\b", ids)
    assert f"case {name}: return getFunctionByType(CHANNEL_TM1621_{role});" in mapping
    assert f"case CHANNEL_TM1621_{role}: return {name};" in mapping

print("THR316D and POWR316D profiles and TM1621 template mappings: PASS")
