# Weryfikacja bety

Uruchamiaj w `desktop/` na Linuksie. Testy GUI wymagają osobnego kompozytora Sway, D-Bus, `grim`, `wtype`, `at-spi2-core` i systemowego Pythona z `python-gobject` oraz `python-pillow`. Skrypt zakłada układ ścieżek Arch Linux. Nie uruchamiaj prób z prywatnym profilem ani przez `sudo`.

```sh
set -e
cargo fmt --check
cargo test --locked
cargo build --release --locked
desktop-file-validate vela.desktop
target/release/vela --version
mkdir -p ../port
for t in quick network tabsearch find pins night markdown styles history addons; do
  /usr/bin/python3 tests/headless.py /usr/bin/python3 "tests/release_$t.py" "$PWD/target/release/vela"
done
/usr/bin/python3 tests/headless.py /usr/bin/python3 tests/release_bar.py "$PWD/target/release/vela" "$PWD/../port/home-"
/usr/bin/python3 tests/headless.py /usr/bin/python3 tests/release_bar.py "$PWD/target/release/vela" "$PWD/../port/empty-" empty
```

Sprawdź `HEADLESS-1`, kod wyjścia i właściwe asercje, nie tylko pojawienie się okna. Próby nowej karty wysyłają dane do serwera na pętli zwrotnej. Test sieci weryfikuje GPC, przerwę w filtrowaniu i początek negocjacji TLS po restarcie. Eksport Markdown sprawdza m.in. anulowanie i pominięcie pól prywatnych. Dodatki są sprawdzane na kontrolnej próbce, nie na całym sklepie.

Porównaj zrzuty 420, 760, 799, 800 i 1280 px oraz niskie okno. Sprawdź widoczność pola i latarni, przejście między układami i obrys aktywnej karty. Nie publikuj profili ani zrzutów z prawdziwymi zakładkami.
