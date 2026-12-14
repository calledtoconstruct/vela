# Vela Engine · laboratorium

Wersja desktopowa nie ładuje tego kodu. To zmiany względem [Servo `de9da00dea`](https://github.com/servo/servo/tree/de9da00dea77dee45444a07f1091dc27a291379a), z zachowaniem licencji MPL 2.0. Pliki dodane przez Velę są w `overlay/`, a zmiany istniejących plików w `servo.patch`. Zestawy reguł pochodzą z `desktop/filters` i nie wymagają ponownego pobrania.

## Odtworzenie na Linuksie

Zainstaluj zależności zgodnie z [instrukcją Servo](https://book.servo.org/building/building.html). W katalogu głównym Veli wykonaj w pustym katalogu docelowym:

```sh
repo=$PWD
git clone --filter=blob:none --no-checkout https://github.com/servo/servo.git ../vela-engine-lab
cd ../vela-engine-lab
git checkout --detach de9da00dea77dee45444a07f1091dc27a291379a
git apply --check "$repo/engine/servo.patch" && git apply "$repo/engine/servo.patch"
cp -R "$repo/engine/overlay/." .
cp "$repo/desktop/filters/easylist.txt" "$repo/desktop/filters/easyprivacy.txt" vela/filters/
CARGO_PROFILE_DEV_DEBUG=0 CARGO_INCREMENTAL=0 cargo build --locked -p servoshell --bin servoshell -j3
for suite in filters beacons gpc render; do python3 "vela/test_$suite.py" || exit 1; done
```

Filtry sieciowe oraz blokada międzywitrynowych `sendBeacon` działają domyślnie. EasyPrivacy zawiera `*$ping,third-party`, więc wyłączenie samego drugiego mechanizmu nie przepuszcza takich żądań. GPC jest opcjonalne: `--pref=vela_global_privacy_control=true`. Test renderowania przy wąskim widoku nie jest testem Androida. `python3 vela/android_preflight.py` sprawdza lokalne narzędzia, nie buduje APK.
