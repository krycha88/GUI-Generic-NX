---
name: wydanie
description: Podbij wersję GUI-Generic-NX, uzupełnij polski changelog i na żądanie wyślij commit. Użyj przy przygotowaniu kolejnego wydania, nie przy samej poprawce kodu lub samym changelogu.
---

<!-- SPDX-FileCopyrightText: 2026 krycha88 -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Wydanie GUI-Generic-NX

Pracuj w repozytorium projektu. Ten workflow obejmuje `platformio.ini`,
`CHANGELOG.md` i zmiany wskazane przez użytkownika. Nie uruchamiaj kompilacji
bez jawnego żądania z nazwą środowiska.

## Wersja i zakres

- Sprawdź `git status --short`, bieżącą gałąź i staged diff. Zachowaj cudze
  i niezwiązane zmiany; nie dołączaj ich automatycznie do wydania.
- Odczytaj `BUILD_VERSION` z `platformio.ini`. Użyj wersji podanej przez
  użytkownika. Przy prośbie „podbij wersję” zachowaj format `NXrr.mm.dd.n`:
  dla dzisiejszej daty zwiększ `n`, dla nowej daty zacznij od `.1`.
  Korzystaj z daty użytkownika w strefie Europe/Warsaw. Jeśli format jest
  inny, zapytaj o wersję zamiast zgadywać.
- Zmień wyłącznie wartość `BUILD_VERSION`. Nie twórz tagu ani GitHub Release
  bez osobnego żądania.
- Przed edycją changeloga ustal zakres wydania: od końcowego hasha ostatniego
  opisanego wydania (`codex-changelog` w `CHANGELOG.md`) do bieżącego HEAD,
  plus lokalne zmiany objęte żądaniem. Zweryfikuj hashe. Jeśli baza jest
  niejednoznaczna, zapytaj o nią. Nie przyjmuj całej historii.

## Changelog

Każdy punkt opisz jednym krótkim zdaniem o tym, co zmienia się dla użytkownika. Powiązane poprawki połącz w jeden punkt.

Użyj [skilla changelog](../changelog/SKILL.md) i jego procedury, przekazując
ustalony powyżej zakres jako zakres tego workflow zamiast domyślnej granicy
zmiany wersji. To pozwala opisać poprawki już zapisane przed podbiciem wersji.
Uwzględnij lokalną zmianę wersji i tylko lokalne poprawki objęte żądaniem.
Nie generuj wpisu opisującego wyłącznie zmianę numeru, jeżeli w zakresie są
rzeczywiste poprawki. Zachowaj wcześniejsze wpisy, a lokalne zmiany i zakres
porównania odnotuj w komentarzu HTML. Nie przypisuj lokalnym zmianom hasha,
który jeszcze ich nie zawiera.

Pomijaj techniczne zmiany domyślnego zestawu flag kompilacji w
`platformio.ini`, takie jak samo włączenie lub wyłączenie `SUPLA_*`. Nie twórz
dla nich sekcji „Konfiguracja”. Funkcję użytkową opisuj na podstawie jej kodu,
nie na podstawie technicznej zmiany flagi.

## Commit i wysłanie

- Samo przygotowanie wydania nie upoważnia do publikacji. Jeśli użytkownik
  poprosił również o commit lub wysłanie zmian, wykonaj te czynności w tym
  samym zadaniu bez ponownego pytania o udzieloną już zgodę.
- Uruchom `git diff --check -- <zmieniane pliki>` i przeczytaj nowy wpis
  changeloga. Stage'uj jawnie tylko pliki należące do zadania. Jeżeli index
  zawiera niezwiązane zmiany, nie dołączaj ich do commita.
- Utwórz commit z numerem wersji. Przed pushem sprawdź docelową gałąź i remote;
  wysyłaj zgodnie z żądaniem i ustaleniami sesji. Nie wysyłaj nieznanych
  wcześniejszych lokalnych commitów bez ustalenia ich zakresu.
- Przy odrzuceniu pusha zakończ z informacją o blokadzie; nie używaj force,
  nie resetuj gałęzi i nie rozwiązuj automatycznie konfliktów wydania.
- Podaj wersję, zmienione pliki, zakres changeloga, dokładną komendę walidacji
  i wynik oraz link do wysłanego commita. Zaznacz brak kompilacji, jeśli jej
  nie zlecono. Nie uznawaj commita lokalnego za opublikowany.

Przykład pełnego wywołania: `$wydanie podbij wersję, uzupełnij changelog
i wyślij zmiany do main`.
