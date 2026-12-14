# Współpraca przy Veli

Zmiany trafiają na `main` przez pull request. Zacznij od aktualnego `main` i utwórz osobną gałąź dla jednej zmiany. Jeśli poprawiasz błąd, pokaż najpierw przypadek, w którym poprzednia wersja zawodzi.

| Obszar | Gdzie zacząć | Jak sprawdzić |
| --- | --- | --- |
| Aplikacja na Linuksa | `desktop/src/main.rs`, `desktop/qt.cpp` | [Testy aplikacji](docs/TESTING.md) |
| Interfejs i dostępność | `desktop/*.hpp`, `desktop/tests/` | Okno szerokie i wąskie, klawiatura i odczyt stanu po akcji |
| Vela Engine | `engine/servo.patch`, `engine/overlay/` | [Budowa i testy na przypiętej wersji Servo](engine/README.md) |

## Przed otwarciem PR

1. Sprawdź `git diff --check` i przejrzyj wszystkie dodawane pliki. Nie dołączaj profili, prywatnych URL-i, lokalnych ścieżek, danych logowania ani katalogów kompilacji.
2. W `desktop/` uruchom `cargo fmt --check`, `cargo test --locked` i `cargo build --release --locked`. Przy zmianie interfejsu uruchom właściwy test w izolacji. Przy zmianie silnika sprawdź próbę pozytywną i negatywną na jego binarce.
3. W opisie podaj zmianę widoczną dla użytkownika, wykonane próby i to, czego nie sprawdzono. Używaj wyłącznie danych testowych. Zgłoszenia poufne: [SECURITY.md](SECURITY.md).

## Scalenie

Przejrzyj różnice względem `main`. Przed scaleniem sprawdź, czy CI zakończyło się powodzeniem dla aktualnego commita PR i czy nie ma otwartych uwag wymagających poprawy. Po zmianie kodu ponów weryfikację. Nie obchodź wymaganych kontroli. Po scaleniu sprawdź wynikowy commit na `main`.
