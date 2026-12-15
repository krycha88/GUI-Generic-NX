---
name: generuj-profile-zigbee
description: Na żądanie wygeneruj nagłówek wbudowanych profili Zigbee z pliku JSON w GUI-Generic-NX. Użyj po zmianie katalogu profili, gdy użytkownik chce odświeżyć nagłówek dla PlatformIO i Arduino CLI.
---

<!-- SPDX-FileCopyrightText: 2026 krycha88 -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Generowanie nagłówka profili Zigbee

Uruchom w katalogu głównym repozytorium:

```powershell
python scripts/embed_zigbee_profiles.py zigbee/profiles/community.json src/src/zigbee
```

Jeśli użytkownik poda plik JSON, przekaż jego ścieżkę zamiast `zigbee/profiles/community.json`. Wynik zapisz w `src/src/zigbee/zigbee_build_profiles.h`, wspólnym dla PlatformIO i Arduino CLI. Przy błędzie generatora podaj komunikat i zakończ. Po powodzeniu sprawdź, że nagłówek istnieje, oraz uruchom `git diff --check -- src/src/zigbee/zigbee_build_profiles.h`. Podaj ścieżkę pliku i wynik. Samo wywołanie skilla obejmuje generowanie nagłówka bez kompilacji ani publikacji.
