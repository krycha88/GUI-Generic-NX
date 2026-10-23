# Generowanie changeloga przez Codex

Uruchomienie w czacie: `Wygeneruj changelog od ostatniego tagu`.
Można też podać zakres: `Wygeneruj changelog od v1.0 do v1.1`.
To procedura wykonywana na żądanie, bez osobnego API i bez automatycznej publikacji.

## Zakres

1. Wykonaj `git status --short`. Domyślnie uwzględniaj wyłącznie commity do
   `HEAD`; lokalne zmiany uwzględnij tylko na wyraźne żądanie użytkownika.
2. Jeśli użytkownik nie podał początku zakresu, znajdź najbliższy osiągalny tag
   przez `git describe --tags --abbrev=0 HEAD`. Jeśli tag wskazuje na `HEAD`,
   użyj `git describe --tags --abbrev=0 HEAD^`, aby opisać bieżące wydanie.
   Jeśli brakuje tagu, historii lub wskazanej referencji, zapytaj o początek
   zakresu; nie przyjmuj całej historii i nie pobieraj jej automatycznie.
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

## Treść

- Pisz po polsku, z perspektywy użytkownika urządzenia.
- Opieraj każdy punkt na rzeczywistej różnicy kodu, nie samym opisie commita.
- Opisuj wynik końcowy porównania; pomijaj cofnięte zmiany i łącz duplikaty.
- Używaj tylko potrzebnych grup: Nowe funkcje, Poprawki, Konfiguracja,
  Zmiany techniczne, Zmiany wymagające działania.
- Wskazuj ograniczenia platformy lub flagi `SUPLA_*`, jeśli wynikają z kodu.
- Migracje, zmiany niezgodne wstecz i konieczność ponownej konfiguracji
  opisuj tylko wtedy, gdy potwierdza je implementacja.
- Nie wymyślaj numeru wersji, daty wydania, wyników testów ani korzyści.
- Nie umieszczaj sekretów, danych osobowych ani surowych konfiguracji.
- Niepotwierdzone wnioski pomiń i zgłoś krótko w odpowiedzi.

## Zapis

1. Sprawdź istnienie `CHANGELOG.md` i przeczytaj jego strukturę przed edycją.
   Zachowaj dotychczasowe wpisy i ręczne zmiany użytkownika.
2. Dla końca zakresu wskazanego dokładnym tagiem użyj nagłówka `## <tag>`.
   W pozostałych przypadkach użyj `## Niewydane`. Dodaj pod nim identyfikator:
   `<!-- codex-changelog: <pełny hash od>..<pełny hash do> -->`.
3. Dodaj nową sekcję przed starszymi wydaniami. Jeśli identyczny zakres już
   istnieje, nie dodawaj go ponownie. Jeśli istnieje ta sama sekcja wydania
   lub Niewydane z innym zakresem, zachowaj ręczne wpisy i scal potwierdzone
   punkty bez duplikatów. Przy niejasnym nakładaniu zakresów zapytaj użytkownika.
4. Jeśli nie ma różnic, nie twórz pustego wpisu. Jeśli zmiany są wyłącznie
   techniczne, opisz je w grupie Zmiany techniczne.
5. Modyfikuj wyłącznie `CHANGELOG.md`. Nie zmieniaj firmware, wersji ani tagów;
   nie wykonuj commitów, push, publikacji, instalacji ani kompilacji.
6. Sprawdź `git diff --check -- CHANGELOG.md` i przeczytaj zapisaną sekcję.
   Dla nowego, nieśledzonego pliku dodatkowo sprawdź jego pełną treść;
   sam `git diff` nie obejmuje plików nieśledzonych.
7. W odpowiedzi podaj plik, porównany zakres, dokładną komendę walidacji
   i jej wynik oraz ewentualne pominięcia. Lista jest szkicem do sprawdzenia.
