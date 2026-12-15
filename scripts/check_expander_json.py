"""Reference JSON/format/transaction checks; does not execute or compile firmware C++."""

import copy
import json
import os
from pathlib import Path
import re
import struct
import tempfile


ROOT = Path(__file__).resolve().parents[1]
FUNCTIONS = dict(relay=1, button=2, binary=3, roller_up=4, roller_down=5,
                 rgb_r=7, rgb_g=8, rgb_b=9, cct_warm=14, cct_cold=15, hvac=16)
TYPES = dict(PCF8574=1, MCP23017=2, PCA9685=3, PCF8575=4, PCA9535=5)
PWM = {"rgb_r", "rgb_g", "rgb_b", "cct_warm", "cct_cold"}
ROLLER = {"roller_up", "roller_down"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def integer(value, maximum):
    require(type(value) is int and 0 <= value <= maximum, "integer range")
    return value


def pairs(items):
    result = {}
    for key, value in items:
        require(key not in result, "duplicate key")
        result[key] = value
    return result


def model(text, occupied=(), enabled=("PCF8574", "MCP23017", "PCA9685", "PCF8575", "PCA9535"), second_bus=True):
    quoted = False
    content = []
    for char in text:
        if char == '"':
            quoted = not quoted
        if quoted or char not in " \t\r\n":
            content.append(char)
    require(len(text.encode()) <= 32768 and len("".join(content).encode()) <= 8192 and "\\" not in text, "size or escaped string")
    data = json.loads(text, object_pairs_hook=pairs)
    require(type(data) is dict and "EXPANDERS" in data and set(data) <= {"NAME", "GPIO", "EXPANDERS"}, "root")
    if "NAME" in data:
        require(type(data["NAME"]) is str and len(data["NAME"]) > 0, "name")
    if "GPIO" in data:
        require(type(data["GPIO"]) is list and len(data["GPIO"]) in {14, 22, 29, 31, 36, 38}, "GPIO array")
        for value in data["GPIO"]:
            integer(value, 65535)
    devices = data["EXPANDERS"]
    require(type(devices) is list and len(devices) <= 5, "device limit")
    slots, addresses, pins = set(), set(), []
    for device in devices:
        require(type(device) is dict and {"slot", "type", "address", "pins"} <= set(device) <= {"slot", "type", "address", "pins", "bus"}, "device fields")
        if device["type"] == "XL9535":
            device["type"] = "PCA9535"
        bus = integer(device.get("bus", 0), 1)
        require(bus == 0 or second_bus, "second bus unavailable")
        slot = integer(device["slot"], 4)
        require(device["type"] in enabled, "driver unavailable")
        require(type(device["address"]) is str and re.fullmatch(r"0x[0-9a-fA-F]{2}", device["address"]), "address format")
        address = int(device["address"], 16)
        valid_address = (0x20 <= address <= 0x27 or 0x38 <= address <= 0x3F) if device["type"] == "PCF8574" else (
            0x40 <= address <= 0x7F and address != 0x70) if device["type"] == "PCA9685" else 0x20 <= address <= 0x27
        require(valid_address and slot not in slots and (bus, address) not in addresses, "address or slot conflict")
        slots.add(slot)
        addresses.add((bus, address))
        require(type(device["pins"]) is list, "pins array")
        used = set()
        for pin in device["pins"]:
            require(type(pin) is dict and set(pin) <= {"pin", "function", "group", "channel", "flags", "active_level", "startup", "button_type", "button_function"}, "pin fields")
            require({"pin", "function"} <= set(pin) and ({"flags", "active_level"} & set(pin)), "required pin fields")
            number = integer(pin["pin"], 7 if device["type"] == "PCF8574" else 15)
            require(number not in used, "duplicate pin")
            used.add(number)
            function = pin["function"]
            require(function in FUNCTIONS, "function")
            require((function in PWM) == (device["type"] == "PCA9685"), "device function")
            group = integer(pin.get("group", 0), 64)
            require(group or function not in PWM | ROLLER, "group required")
            flags = integer(pin.get("flags", 0), 255)
            if "active_level" in pin:
                require(type(pin["active_level"]) is str and pin["active_level"] in {"LOW", "HIGH"}, "active level")
                flags = (flags & ~1) | int(pin["active_level"] == "LOW")
            if "startup" in pin:
                require(function == "relay" or function in PWM, "startup function")
                require(pin["startup"] in {"off", "on", "restore"}, "startup")
                flags = (flags & ~0xC0) | {"restore": 0, "off": 0x40, "on": 0xC0}[pin["startup"]]
            require(function not in {"relay"} | PWM or {"flags", "startup"} & set(pin), "startup required")
            for field, limit, mask, shift in (("button_type", 3, 6, 1), ("button_function", 7, 0x38, 3)):
                if field in pin:
                    require(function == "button", "button parameter")
                    flags = (flags & ~mask) | integer(pin[field], limit) << shift
            channel = integer(pin["channel"], 127) if "channel" in pin else None
            pins.append(dict(slot=slot, pin=number, function=function, group=group, channel=channel, flags=flags))
    require(len(pins) <= 68, "pin limit")
    for function_set in (ROLLER, PWM):
        for group in {p["group"] for p in pins if p["function"] in function_set}:
            components = [p["function"] for p in pins if p["group"] == group and p["function"] in function_set]
            require(len(components) == len(set(components)), "duplicate grouped component")
            if function_set == ROLLER:
                require(set(components) == ROLLER, "roller pair")
            else:
                rgb = set(components) & {"rgb_r", "rgb_g", "rgb_b"}
                require(not rgb or len(rgb) == 3, "RGB components")
                require("cct_cold" not in components or "cct_warm" in components, "CCT components")
    for pin in pins:
        if pin["function"] not in ROLLER | PWM:
            continue
        siblings = [p for p in pins if p["group"] == pin["group"] and
                    ((p["function"] in ROLLER) == (pin["function"] in ROLLER)) and p["function"] in ROLLER | PWM]
        explicit = {p["channel"] for p in siblings if p["channel"] is not None}
        require(len(explicit) <= 1, "group channel mismatch")
        if explicit:
            for sibling in siblings:
                sibling["channel"] = next(iter(explicit))
    assigned = {}
    for pin in pins:
        channel = pin["channel"]
        if channel is None:
            continue
        require(channel not in occupied, "channel occupied")
        if channel in assigned:
            other = assigned[channel]
            require(pin["group"] and pin["group"] == other["group"] and
                    ((pin["function"] in ROLLER and other["function"] in ROLLER) or
                     (pin["function"] in PWM and other["function"] in PWM)), "channel duplicate")
        assigned[channel] = pin
    ranges = {"relay": (0, 16), "button": (16, 32), "binary": (65, 81), "hvac": (36, 40)}
    for pin in pins:
        if pin["channel"] is not None:
            continue
        preferred = (32, 36) if pin["function"] in ROLLER else (112, 128) if pin["function"] in PWM else ranges[pin["function"]]
        candidates = list(range(*preferred)) + ([] if pin["function"] == "hvac" else list(range(128)))
        channel = next((n for n in candidates if n not in assigned and n not in occupied), None)
        require(channel is not None, "no free channels")
        pin["channel"] = channel
        assigned[channel] = pin
        if pin["function"] in ROLLER | PWM:
            family = ROLLER if pin["function"] in ROLLER else PWM
            for sibling in pins:
                if sibling["group"] == pin["group"] and sibling["function"] in family:
                    sibling["channel"] = channel
    require(sum(p["function"] == "hvac" for p in pins) <= 4, "HVAC limit")
    blob = bytes((2, len(devices), len(pins)))
    blob += b"".join(bytes((d["slot"], TYPES[d["type"]], int(d["address"], 16), d.get("bus", 0))) for d in devices)
    blob += b"".join(bytes((p["slot"], p["pin"], FUNCTIONS[p["function"]], p["group"], p["channel"], p["flags"])) for p in pins)
    return pins, blob


def tests():
    example = json.loads((ROOT / "examples/expander_mcp23017.json").read_text())
    pins, blob = model(json.dumps(example))
    assert [p["channel"] for p in pins] == [0, 16, 65]
    assert len(blob) == 25 and blob[:7] == bytes((2, 1, 3, 0, 2, 0x20, 0))
    checks = 1
    boneio = json.loads((ROOT / "examples/boneio_32_gpio_expanders.json").read_text())
    for text in (json.dumps(boneio, indent=2), json.dumps(boneio, indent=2).replace("\n", "\r\n")):
        assert len(text.encode()) > 8192 and len(model(text)[0]) == 67
        checks += 1
    combined = {"NAME": "SUPLA-ESP8266", "GPIO": [0,0,544,0,256,0,0,0,0,0,608,640,0,0], **example}
    assert model(json.dumps(combined))[1] == blob
    checks += 1

    def rejected(data, **kwargs):
        nonlocal checks
        try:
            model(data if isinstance(data, str) else json.dumps(data), **kwargs)
        except (ValueError, KeyError, TypeError):
            checks += 1
        else:
            raise AssertionError("invalid fixture accepted")

    rejected('{"EXPANDERS":[],"EXPANDERS":[]}')
    for section in ("GPIO", "DEVICE", "SENSORS", "OLED", "PROTECTION"):
        rejected({**example, section: {}})
    rejected('{"EXPANDERS":[')
    rejected(json.dumps(example) + " junk")
    rejected(" " * 8193)
    rejected(json.dumps(example) + " " * 32768)
    rejected({**example, "GPIO": [0]})
    rejected(example, enabled=())
    conflict = copy.deepcopy(example)
    conflict["EXPANDERS"][0]["pins"][0]["channel"] = 0
    rejected(conflict, occupied={0})
    rejected({"EXPANDERS": example["EXPANDERS"] * 2})
    for field, value in (("slot", 5), ("address", "0x28"), ("type", "unknown"), ("bus", "Wire1"), ("bus", 2)):
        bad = copy.deepcopy(example)
        bad["EXPANDERS"][0][field] = value
        rejected(bad)
    for field, value in (("pin", 16), ("pin", "P10"), ("function", "unknown"),
                         ("active_level", 1), ("active_level", "low"), ("inverted", True), ("channel", 128), ("flags", 256),
                         ("startup", "unknown"), ("group", -1)):
        bad = copy.deepcopy(example)
        bad["EXPANDERS"][0]["pins"][0][field] = value
        rejected(bad)
    bad = copy.deepcopy(example)
    bad["EXPANDERS"][0]["pins"].append(bad["EXPANDERS"][0]["pins"][0])
    rejected(bad)
    bad = copy.deepcopy(example)
    for p in bad["EXPANDERS"][0]["pins"]:
        p["channel"] = 10
    rejected(bad)
    rejected(example, occupied=set(range(128)))
    bad = copy.deepcopy(example)
    bad["EXPANDERS"][0]["pins"] = [{"pin": 0, "function": "roller_up", "group": 1, "flags": 0}]
    rejected(bad)

    big = {"EXPANDERS": [dict(slot=s, type="MCP23017", address=f"0x{0x20+s:02x}",
                                  pins=[dict(pin=p, function="relay", group=s*16+p+1, active_level="LOW", startup="off") for p in range(16)]) for s in range(2)]}
    planned, encoded = model(json.dumps(big))
    assert len(planned) == 32 and len({p["channel"] for p in planned}) == 32 and len(encoded) == 203
    checks += 1
    maximum = {"EXPANDERS": [dict(slot=s, type="MCP23017", address=f"0x{0x20+s:02x}",
                                      pins=[dict(pin=p, function="binary", flags=0) for p in range(16 if s < 4 else 4)]) for s in range(5)]}
    planned, encoded = model(json.dumps(maximum))
    assert len(planned) == 68 and len(encoded) == 431 and encoded[:3] == bytes((2, 5, 68))
    checks += 1
    maximum["EXPANDERS"][4]["pins"].append(dict(pin=4, function="binary", flags=0))
    rejected(maximum)
    for d, p in ((0, 0), (1, 1), (4, 16), (4, 32), (5, 68)):
        fixture = bytes((1, d, p)) + bytes(3*d + 6*p)
        assert len(fixture) == 3 + 3*d + 6*p <= 426
    checks += 1

    two_bus = copy.deepcopy(example)
    second = copy.deepcopy(two_bus["EXPANDERS"][0])
    second.update(slot=1, type="PCF8575", bus=1)
    second["pins"] = [dict(pin=15, function="binary", active_level="HIGH")]
    two_bus["EXPANDERS"].append(second)
    assert len(model(json.dumps(two_bus))[0]) == 4
    checks += 1
    rejected(two_bus, second_bus=False)
    second["bus"] = 0
    rejected(two_bus)

    with tempfile.TemporaryDirectory() as directory:
        target, temporary = Path(directory) / "ioExpanders", Path(directory) / "ioExpanders.tmp"
        old, new = bytes((1, 0, 0)), blob
        for fault in ("open", "short_write", "verify", "rename", None):
            target.write_bytes(old)
            if fault != "open":
                temporary.write_bytes(new[:-1] if fault == "short_write" else new)
                if temporary.read_bytes() == new and fault not in {"verify", "rename"}:
                    os.replace(temporary, target)
            assert target.read_bytes() == (new if fault is None else old)
            checks += 1
    print(f"PASS: {checks} reference JSON/format/host-transaction checks; firmware C++ not executed")


if __name__ == "__main__":
    tests()
