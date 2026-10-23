---
name: changelog
description: Generuj lub aktualizuj polski CHANGELOG.md projektu GUI-Generic-NX na podstawie różnic kodu od ostatniego tagu albo między wskazanymi referencjami Git. Użyj przy prośbie o listę zmian do wydania.
---

# Changelog

Przeczytaj [procedurę generowania changeloga](../../../.codex/changelog.md)
w katalogu głównym tego repozytorium i wykonaj ją.

- `$changelog` oznacza: wygeneruj changelog od ostatniego tagu do `HEAD`.
- Jeśli użytkownik dopisał zakres, np. `$changelog od v1.0 do v1.1`, użyj go
  zamiast zakresu domyślnego.
- Zapisz wynik po polsku w `CHANGELOG.md`, zachowując istniejące wpisy.
- Samo wywołanie skilla nie upoważnia do commitowania ani publikacji zmian.
