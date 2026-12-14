<p align="center"><img src="desktop/art/vela.png" width="84" alt=""></p>
<h1 align="center">Vela</h1>
<p align="center">Przeglądarka dla Linuksa · 0.1.0-beta.1 · Rust + Qt WebEngine</p>

![Nowa karta Veli z panoramą Miami i latarnią](docs/desktop.png)

Vela otwiera zapisaną sesję bez ładowania wszystkich kart naraz. Wpisz fragment nazwy lub grupy w wyszukiwarce kart. Dopiero gdy wybierzesz uśpioną stronę, przeglądarka ją pobierze.

[Uruchomienie](#uruchomienie) · [Testy](docs/TESTING.md) · [Współpraca](CONTRIBUTING.md) · [Ograniczenia bety](CHANGELOG.md) · [Vela Engine](engine/README.md)

## Uruchomienie

Beta ze źródeł. Sprawdzona na Linuksie x86_64 z Waylandem i Qt WebEngine 6.140.0. Potrzebujesz aktualnego Rust z Cargo, kompilatora C++20, pkg-config, libsecret, Qt 6 WebEngine Widgets i obsługi WebP. Na Arch Linux odpowiadają im pakiety `rust`, `base-devel`, `libsecret`, `qt6-webengine` i `qt6-imageformats`. Używaj aktualnych pakietów systemowych.

```sh
git clone https://github.com/forgoneops/vela.git
cd vela/desktop
cargo build --locked --release
target/release/vela --help
target/release/vela --version
target/release/vela --private
```

Bez `--private` Vela korzysta z lokalnej biblioteki i profilu Qt WebEngine. Pierwsze próby wykonaj na osobnym koncie testowym. Przed importem zrób kopię danych. Import nie synchronizuje urządzeń.

## Na co warto spojrzeć

<img src="docs/narrow.png" align="right" width="213" alt="Wąskie okno desktopowe">

| Skrót | Działanie |
| --- | --- |
| Ctrl+L | Zaznacz adres |
| Ctrl+Shift+E | Wybierz wyszukiwarkę |
| Ctrl+Shift+A | Znajdź otwartą kartę |
| Ctrl+Shift+Y | Przypnij lub odepnij kartę |
| Ctrl+D | Dodaj lub usuń zakładkę |
| Ctrl+Shift+O | Otwórz bibliotekę |
| Ctrl+F | Znajdź tekst na stronie |
| Ctrl+Alt+D | Otwórz ustawienia prywatności sieci |

Na nowej karcie `Esc` czyści zapytanie. Strzałka i `Enter` otwierają adres lub uruchamiają wyszukiwanie. W ustawieniach możesz przyciemnić jasne strony. Bieżący dokument da się zapisać lokalnie jako Markdown.

<br clear="right">

## Dwa tory rozwoju

- **[Desktop](desktop/)**: Rust zarządza m.in. sesją, historią i regułami filtrowania. Natywny interfejs korzysta z Qt Widgets przez C++. Strony renderuje systemowy Qt WebEngine oparty na Chromium.
- **[Vela Engine](engine/)**: eksperymentalny fork Servo zapisany jako zestaw zmian do konkretnej rewizji. Ma osobne testy HTTP i renderowania. Nie obsługuje kart tej bety.

Nie ma jeszcze wydania na telefon, synchronizacji ani pełnej zgodności z Chrome Web Store. Wąski widok na ilustracji to okno desktopowe.

## Dane i licencje

Zapytania trafiają do wybranej wyszukiwarki. Prywatne okno nie ukrywa adresu IP. Listy filtrów są dołączone do źródeł, bez automatycznych aktualizacji. Zobacz [zasady zgłoszeń](SECURITY.md), [fonty i komponenty](desktop/THIRD_PARTY.md), [EasyList i EasyPrivacy](desktop/filters/NOTICE.md) oraz [licencję zmian Servo](engine/LICENSE). Pozostały autorski kod i grafika nie mają obecnie odrębnej licencji na redystrybucję.
