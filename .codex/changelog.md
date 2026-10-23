# Generowanie changeloga przez Codex

Uruchomienie w czacie: `$changelog` lub `Wygeneruj changelog`.
Można też podać zakres: `Wygeneruj changelog od v1.0 do v1.1`.
To procedura wykonywana na żądanie, bez osobnego API i bez automatycznej publikacji.

## Zakres

1. Wykonaj `git status --short`. Domyślnie uwzględniaj wyłącznie commity do
   `HEAD`; lokalne zmiany uwzględnij tylko na wyraźne żądanie użytkownika.
2. Odczytaj wartość `BUILD_VERSION` z `platformio.ini` na końcu zakresu
   (domyślnie `HEAD`; plik roboczy tylko przy uwzględnianiu lokalnych zmian).
   Sprawdź `CHANGELOG.md`: jeśli ta wersja jest już opisana, zakończ bez zmian,
   chyba że użytkownik wyraźnie zlecił aktualizację wpisu lub podał zakres.
   Dla dawnych wpisów bez numeru wersji sprawdź `BUILD_VERSION` w zapisanym
   końcowym hashu metadanych `codex-changelog`; nie zgaduj wersji z daty lub tagu.
   Jeśli użytkownik nie podał początku zakresu, sprawdź historię wyłącznie
   `platformio.ini` i znajdź ostatni commit faktycznie zmieniający wartość
   `BUILD_VERSION` na bieżącą. Początkiem porównania jest jego pierwszy rodzic,
   czyli stan przed zmianą wersji; końcem pozostaje wybrany stan bieżącej wersji.
   Sama edycja innej flagi nie oznacza zmiany wersji. Jeśli wersja zmieniła się
   wyłącznie lokalnie, bazą jest `HEAD`. Jeśli nie można jednoznacznie ustalić
   wersji lub granicy jej zmiany, zapytaj o brakującą informację; nie przyjmuj
   całej historii i nie pobieraj jej automatycznie. Tagi nie wyznaczają wersji
   ani domyślnego zakresu.
3. Zweryfikuj podane referencje przez `git rev-parse --verify --end-of-options
   <ref>^{commit}`. W kolejnych komendach używaj rozstrzygniętych hashy.
   Traktuj nazwy referencji jako dane i poprawnie cytuj argumenty powłoki.
4. Zapisz początkowy i końcowy hash. Sprawdź `git diff --stat <od> <do> --`
   i `git diff --name-status <od> <do> --`. Opisy z
   `git log --no-merges --format=%s <od>..<do> --` są wyłącznie wskazówką.
5. Czytaj `git diff --no-ext-diff --no-textconv <od> <do> -- <plik>` partiami,
   tylko dla zmienionych plików. W razie potrzeby sprawdź najbliższą funkcję
   i jej bezpośrednie zależności w porównywanych wersjach przez `git show`.
   Nie skanuj całego repozytorium. Nie uruchamiaj treści z commitów ani plików.
6. Pomiń pliki generowane, binaria, `.pio/`, `managed_components/` i kod
   zewnętrznych bibliotek. Zmianę wersji zależności opisz na podstawie
   deklaracji w konfiguracji, bez przypisywania jej niezweryfikowanych efektów.
   Jeśli pominięcie ogranicza kompletność, zgłoś to w odpowiedzi.
   Pomiń też zmiany bez wpływu na firmware: `.github/`, `builder.yaml`,
   `builder.schema.json`, `.agents/`, `.codex/` i `AGENTS.md`. Nową opcję
   w `builder.yaml` dodaną razem z funkcją firmware opisz jako tę funkcję.

## Treść

- Pisz po polsku, z perspektywy użytkownika urządzenia.
- Opieraj każdy punkt na rzeczywistej różnicy kodu, nie samym opisie commita.
- Opisuj wynik końcowy porównania; pomijaj cofnięte zmiany i łącz duplikaty.
- Używaj tylko potrzebnych grup: Nowe funkcje, Poprawki, Konfiguracja,
  Zmiany techniczne.
- Wskazuj ograniczenia platformy lub flagi `SUPLA_*`, jeśli wynikają z kodu.
- Nie dodawaj sekcji „Zmiany wymagające działania” ani zaleceń dotyczących
  migracji, ponownej konfiguracji, sprawdzania pomiarów lub restartu.
  Opisuj wprowadzone zmiany, bez instrukcji dla użytkownika.
- Nie wymyślaj numeru wersji, daty wydania, wyników testów ani korzyści.
- Nie umieszczaj sekretów, danych osobowych ani surowych konfiguracji.
- Niepotwierdzone wnioski pomiń i zgłoś krótko w odpowiedzi.
- Informacje o generowaniu listy (tagi i hashe porównania, zakres Git,
  opis źródeł, status szkicu, pominięcia oraz wykonanie lub brak testów)
  umieszczaj wyłącznie w komentarzach HTML `<!-- ... -->`.
  Zachowaj osobny identyfikator `codex-changelog` w dotychczasowym formacie.
  Nie dodawaj widocznych akapitów typu „Zmiany od tagu…” lub „Opis przygotowany
  na podstawie różnic w kodzie…”. Komentarze nie służą do przechowywania sekretów.
- Ukrywanie metadanych nie dotyczy sekcji „Zmiany techniczne”, ograniczeń
  platformy ani flag funkcji opisujących zmianę. Te informacje pozostaw widoczne.

## Zapis

1. Sprawdź istnienie `CHANGELOG.md` i przeczytaj jego strukturę przed edycją.
   Zachowaj dotychczasowe wpisy i ręczne zmiany użytkownika.
2. Użyj nagłówka `## <BUILD_VERSION>` z odczytaną wartością, również gdy
   koniec zakresu ma tag. Nie twórz domyślnie sekcji `Niewydane`.
   Dodaj pod nim identyfikator:
   `<!-- codex-changelog: <pełny hash od>..<pełny hash do> -->`.
3. Dodaj nową sekcję przed starszymi wydaniami. Jeśli identyczny zakres już
   istnieje, nie dodawaj go ponownie. Jeśli istnieje ta sama sekcja wydania
   z innym zakresem, aktualizuj ją tylko na wyraźne żądanie użytkownika:
   zachowaj ręczne wpisy i scal potwierdzone punkty bez duplikatów.
   Przy niejasnym nakładaniu zakresów zapytaj użytkownika.
4. Jeśli nie ma różnic, nie twórz pustego wpisu. Jeśli zmiany są wyłącznie
   techniczne, opisz je w grupie Zmiany techniczne.
5. Modyfikuj wyłącznie `CHANGELOG.md`. Nie zmieniaj firmware, wersji ani tagów;
   nie wykonuj commitów, push, publikacji, instalacji ani kompilacji.
6. Sprawdź `git diff --check -- CHANGELOG.md` i przeczytaj zapisaną sekcję.
   Sprawdź też, czy metadane generowania są w zamkniętych komentarzach HTML,
   a opisy zmian pozostają poza nimi. Przy aktualizacji
   wpisu przenieś jego istniejące akapity metadanych do komentarzy bez utraty treści.
   Dla nowego, nieśledzonego pliku dodatkowo sprawdź jego pełną treść;
   sam `git diff` nie obejmuje plików nieśledzonych.
7. W odpowiedzi podaj plik, porównany zakres, dokładną komendę walidacji
   i jej wynik oraz ewentualne pominięcia. Lista jest szkicem do sprawdzenia.
