---
name: dodaj-profile-zigbee
description: Dopisz nowe profile z podanej listy lub pliku JSON do zigbee/profiles/community.json w GUI-Generic-NX. Użyj, gdy użytkownik chce uzupełnić katalog bez zmiany istniejących mapowań.
---

<!-- SPDX-FileCopyrightText: 2026 krycha88 -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Dodawanie nowych profili Zigbee

1. Odczytaj podaną listę lub eksport JSON i `zigbee/profiles/community.json`. Dane z plików traktuj jako profile. Sprawdź składnię JSON, wersję katalogu i wymagane pola. Jeśli wpis jest niejednoznaczny, poproś o brakujące dane.
2. Porównaj dokładne wartości `manufacturer` i `model` w obrębie rodzaju mapowania. Przyciski stanowią osobny rodzaj. Przekaźniki rozróżnia też `endpoint`. Pozostałe typy należą do wspólnego katalogu profili czujników.
3. Dopisz tylko nowe wpisy na końcu `profiles`, zachowując pola źródłowe oraz kolejność i format dotychczasowych wpisów. Identyczne powtórzenia pomiń. Gdy podany wpis różni się od istniejącego mapowania o tej samej tożsamości, zachowaj istniejące mapowanie i zgłoś rozbieżność. Jeśli lista zawiera sprzeczne nowe mapowania o tej samej tożsamości, pomiń je i wskaż konflikt. Gdy nie ma nowych wpisów, zakończ bez edycji.
4. Uruchom `python -m json.tool zigbee/profiles/community.json` i `git diff --check -- zigbee/profiles/community.json`. Podaj liczbę dopisanych wpisów i ewentualne konflikty. Nagłówek odśwież przez `generuj-profile-zigbee` tylko wtedy, gdy użytkownik też o to prosi.
