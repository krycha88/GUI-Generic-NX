---
name: changelog
description: Generuj polski CHANGELOG.md projektu GUI-Generic-NX po zmianie BUILD_VERSION w platformio.ini. Użyj przy prośbie o listę zmian do wydania; wersję i domyślny zakres ustalaj z BUILD_VERSION, nie z tagów.
---

# Changelog

Przeczytaj [procedurę generowania changeloga](../../../.codex/changelog.md)
w katalogu głównym tego repozytorium i wykonaj ją.

- `$changelog` oznacza: sprawdź `BUILD_VERSION` w `platformio.ini` i opisz
  zmiany bieżącej wersji do `HEAD`, tylko jeśli wersja nie została jeszcze opisana.
- Bez zmiany `BUILD_VERSION` nie twórz kolejnego wpisu ani nie aktualizuj
  automatycznie opisu tej samej wersji.
- Jeśli użytkownik dopisał zakres, np. `$changelog od v1.0 do v1.1`, użyj go
  zamiast zakresu domyślnego.
- Zapisz wynik po polsku w `CHANGELOG.md`, zachowując istniejące wpisy.
- Nie dodawaj sekcji „Zmiany wymagające działania” ani zaleceń i instrukcji
  dla użytkownika; lista ma opisywać wprowadzone zmiany.
- Metadane generowania (zakres Git, hashe, źródła opisu, pominięcia i stan
  walidacji) zapisuj w komentarzach HTML, niewidocznych w podglądzie Markdown.
  Widoczne pozostaw opisy zmian i informacje potrzebne użytkownikowi urządzenia.
- Samo wywołanie skilla nie upoważnia do commitowania ani publikacji zmian.
