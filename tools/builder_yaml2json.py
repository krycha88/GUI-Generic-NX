#!/usr/bin/env python3
"""Generuje builder.json z builder.yaml i sprawdza go schematem builder.schema.json.

builder.yaml jest źródłem opisu opcji dla GUI Generic Builder. builder.json powstaje
z niego tym skryptem i nie należy go edytować ręcznie.

Użycie (z katalogu repozytorium):
  python3 tools/builder_yaml2json.py           # sprawdza builder.yaml i zapisuje builder.json
  python3 tools/builder_yaml2json.py --check   # tylko sprawdza, czy builder.json jest aktualny

Wymaga: pip install pyyaml jsonschema
"""

import argparse
import json
import sys
from pathlib import Path

try:
    import yaml
    from jsonschema import Draft202012Validator
except ImportError as e:
    sys.exit(f"Brak modułu {e.name}. Zainstaluj: pip install pyyaml jsonschema")

ROOT = Path(__file__).resolve().parent.parent
YAML_FILE = ROOT / "builder.yaml"
SCHEMA_FILE = ROOT / "builder.schema.json"
JSON_FILE = ROOT / "builder.json"

META_KEYS = ("version", "Opis struktury", "BOARDS", "SECTIONS")
DEP_KEYS = ("depOn", "depOff", "depRel", "depOpt")


class UniqueKeyLoader(yaml.SafeLoader):
    """SafeLoader, który zgłasza błąd przy powtórzonym kluczu zamiast go nadpisać."""

    def construct_mapping(self, node, deep=False):
        seen = set()
        for key_node, _ in node.value:
            key = self.construct_object(key_node, deep=deep)
            if key in seen:
                raise yaml.constructor.ConstructorError(
                    None, None, f"powtórzony klucz {key!r}", key_node.start_mark)
            seen.add(key)
        return super().construct_mapping(node, deep)


def to_json(value, level=0):
    """Serializacja w stylu builder.json: taby, listy w jednej linii,
    obiekty zawierające same listy (np. soc) też w jednej linii."""
    scalar = lambda v: json.dumps(v, ensure_ascii=False)
    if isinstance(value, list):
        return "[" + ", ".join(scalar(v) for v in value) + "]"
    if isinstance(value, dict):
        if not value:
            return "{}"
        if all(isinstance(v, list) for v in value.values()):
            return "{" + ", ".join(f"{scalar(k)}: {to_json(v)}" for k, v in value.items()) + "}"
        indent = "\t" * (level + 1)
        items = [f"{indent}{scalar(k)}: {to_json(v, level + 1)}" for k, v in value.items()]
        return "{\n" + ",\n".join(items) + "\n" + "\t" * level + "}"
    return scalar(value)


def semantic_errors(data):
    """Sprawdzenia, których nie wyrazi JSON Schema: powiązania między opcjami."""
    errors, warnings = [], []
    sections = [k for k in data if k not in META_KEYS]
    options = {}
    for section in sections:
        if section not in data.get("SECTIONS", {}):
            errors.append(f"sekcja {section} nie ma wpisu w SECTIONS")
        for name in data[section]:
            if name in options:
                errors.append(f"opcja {name} jest w sekcjach {options[name]} i {section}")
            options[name] = section
    for name, section in options.items():
        opt = data[section][name]
        for key in DEP_KEYS:
            for ref in opt.get(key, []):
                if ref not in options:
                    warnings.append(f"{name}.{key}: nieznana opcja {ref}")
        for ref in opt.get("replaces", []):
            if ref in options:
                errors.append(f"{name}.replaces: opcja {ref} nadal istnieje")
        for key in ("only", "exclude"):
            for soc in opt.get("soc", {}).get(key, []):
                if soc not in data.get("BOARDS", {}):
                    warnings.append(f"{name}.soc.{key}: układ {soc} nie jest w BOARDS")
    return errors, warnings


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true",
                        help="nie zapisuj, tylko sprawdź zgodność builder.json z builder.yaml")
    args = parser.parse_args()

    data = yaml.load(YAML_FILE.read_text(encoding="utf-8"), Loader=UniqueKeyLoader)
    schema = json.loads(SCHEMA_FILE.read_text(encoding="utf-8"))

    failed = False
    for err in sorted(Draft202012Validator(schema).iter_errors(data), key=lambda e: list(e.path)):
        path = "/".join(str(p) for p in err.path) or "(korzeń)"
        print(f"BŁĄD schematu: {path}: {err.message}", file=sys.stderr)
        failed = True
    errors, warnings = semantic_errors(data)
    for msg in warnings:
        print(f"UWAGA: {msg}", file=sys.stderr)
    for msg in errors:
        print(f"BŁĄD: {msg}", file=sys.stderr)
    if failed or errors:
        return 1

    output = to_json(data) + "\n"
    current = JSON_FILE.read_text(encoding="utf-8") if JSON_FILE.exists() else None
    if args.check:
        if current != output:
            print("builder.json nie odpowiada builder.yaml. Uruchom: python3 tools/builder_yaml2json.py",
                  file=sys.stderr)
            return 1
        print("builder.json jest aktualny")
        return 0
    if current == output:
        print("builder.json bez zmian")
    else:
        JSON_FILE.write_text(output, encoding="utf-8")
        print(f"zapisano builder.json (version {data['version']})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
