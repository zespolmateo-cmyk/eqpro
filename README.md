# Mateo EQ Pro – VST3 (Windows 64-bit)

Muzyczny korektor w stylu Scaler EQ Pro: 12 pasm, pasma, które znają tonację utworu (KEY), EQ grany z klawiatury MIDI, dynamiczny EQ na każdym paśmie i asystent **AI ASSIST**, który słucha śladu i sam ustawia pasma. Czarny panel, boki z hebanu, okrągłe logo **M**, pokrętła i przyciski 3D, kolorowe skale i dużo animacji.

![AI ASSIST](docs/eq_ai.png)
![KEY / SCALE](docs/eq_key.png)
![LIVE MIDI](docs/eq_live.png)
![DYNAMICS](docs/eq_dyn.png)

## Funkcje

| Moduł | Co robi |
|---|---|
| **12 pasm** | Peak, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt oraz 3 pasma muzyczne: **Key Peak**, **Key Low Shelf**, **Key High Shelf**. Częstotliwość 10 Hz – 22 kHz, gain ±30 dB, Q 0.1–40 |
| **Low Cut / High Cut** | nachylenie **płynnie** od 6 do 96 dB/okt (nie tylko skoki co 12 dB) + rezonans |
| **Pasma KEY** | podbijają nuty ze skali, a nuty spoza skali przycinają. **RANGE** to zakres w oktawach, **OUT-OF-KEY** – ile przycinać nuty spoza skali, **FOCUS** – szerokość każdej nuty w półtonach |
| **Skale** | 14 skal (Major, Minor, Harmonic/Melodic Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, pentatoniki, Blues, Chromatic, Custom). 3 sloty **A / B / C** – automatyką parametru *Scale Slot* zmieniasz tonację w trakcie utworu |
| **DETECT KEY** | rozpoznaje tonację z audio, które przechodzi przez wtyczkę |
| **MIDI LEARN** | grasz nuty na klawiaturze MIDI i one stają się skalą. Klikając klawisze na ekranie robisz własną skalę |
| **Dynamic EQ** | na każdym paśmie: THRESH, RATIO, ATTACK, RELEASE, tryb COMPRESS albo EXPAND, zewnętrzny sidechain (EXT SC) |
| **Stereo na pasmo** | każde pasmo działa na Stereo, Mid, Side, L albo R |
| **LIVE MIDI** | każda zagrana nuta otwiera wąskie pasmo na swojej wysokości (z harmonicznymi). GAIN, Q, HARMONICS, VELOCITY, obwiednia ADSR, tryb CUT (wycina zamiast podbijać) i SOLO NOTES (słychać tylko zagrane nuty) |
| **DYNAMICS** | dynamiczny low shelf (BASS COMP – pilnuje dudniącego dołu) i high shelf (HF COMP – ostre góry) |
| **MASTER** | INPUT, OUTPUT, WIDTH (0–200 %), MONO BASS z częstotliwością, GAIN MATCH (wyrównuje głośność wej./wyj., żeby oceniać EQ, a nie głośność), limitery wejścia i wyjścia z CEILING, mierniki peak/RMS |
| **AI ASSIST** | opis niżej |
| **Presety** | 42 presety fabryczne w 11 kategoriach (Vocals, Bass, Drums, Guitar, Keys, Orchestra, Synth, Master, Mix Bus, Sound Design, Templates), własne presety (**SAVE**), porównanie **A / B** z **COPY**, **UNDO / REDO** |
| **Wyświetlacz** | analizator widma przed i po EQ (z pamięcią szczytów), krzywa każdego pasma i krzywa całkowita, ruch pasm dynamicznych na żywo, klawiatura pod wykresem świecąca nutami, które grają w utworze, zakres ±6/12/24/36 dB |
| **Inne** | zero opóźnienia, okno skalowane 60–160 %, podpowiedzi po najechaniu, pełny zapis w projekcie |

## AI ASSIST – jak działa (uczciwie)

Kliknij **AI ASSIST** (albo **LISTEN** w zakładce AI ASSIST) i puść ślad na ok. 8 sekund. Wtyczka:

1. rozpoznaje źródło: Vocal, Bass, Drums, Guitar, Keys/Piano, Synth albo Full Mix (możesz też wybrać ręcznie),
2. porównuje widmo z krzywą docelową dla tego źródła w stylu **Warm / Neutral / Bright**,
3. stawia do 4 pasm korekcji (np. „Too much warmth / mud around 353 Hz −5.4 dB”), w razie potrzeby Low Cut,
4. szuka **rezonansów** (dźwięk, który stoi w miejscu, a nie zmienia się z nutami) i daje na nie dynamiczny notch – działa tylko wtedy, gdy rezonans się pojawia,
5. rozpoznaje tonację, ustawia ją w slocie skali i dodaje delikatne pasmo **Key Peak**.

Pasma od AI mają znaczek **AI**. Pokrętło **AMOUNT** zmniejsza albo zwiększa wszystko, co zrobił asystent (0–150 %), a **REMOVE AI** usuwa jego pasma. Każdy ruch można cofnąć (UNDO).

Ważne: to nie jest sieć neuronowa wytrenowana na tysiącach nagrań ani usługa w chmurze. To lokalna analiza dźwięku (pomiar widma, cechy sygnału, klasyfikacja, wykrywanie rezonansów i tonacji), która działa w całości w Twoim komputerze, bez internetu. Traktuj wynik jako dobry punkt startowy, a nie gotowy miks – zawsze sprawdź uszami.

## Obsługa wykresu

- **Dwuklik** w pustym miejscu tworzy pasmo, dwuklik na kropce je usuwa.
- **Przeciąganie** kropki: częstotliwość i gain (Shift = precyzyjnie).
- **Kółko myszy** na kropce: Q (a w Low/High Cut – nachylenie).
- **Alt + klik**: solo pasma (słychać tylko to, co robi to pasmo).
- **Prawy klik** na kropce: typ, stereo, dynamika, solo, usuń.
- Napisy w lewym górnym rogu: **RANGE** zmienia zakres dB, **PRE** włącza widmo przed EQ.
- Kafelki **1–12** pod wykresem wybierają pasmo, prawy klik na kafelku włącza/wyłącza pasmo.

## MIDI i sidechain

- Żeby używać **LIVE MIDI** albo **MIDI LEARN**, skieruj ścieżkę MIDI do Mateo EQ Pro (w większości DAW: wyjście ścieżki MIDI → Mateo EQ Pro).
- **EXT SC** działa, gdy w DAW włączysz wejście sidechain wtyczki i podasz na nie inny ślad (np. stopa steruje dołem basu).

## Budowanie przez GitHub (tak jak poprzednie wtyczki Mateo)

1. Załóż nowe repozytorium, np. **MateoEQPro**.
2. Wgraj **wszystkie** pliki z tego folderu, razem z ukrytym folderem `.github` (folder `build` nie jest potrzebny).
3. Wejdź w **Actions** → *Build Mateo EQ Pro (Windows VST3)*. Uruchamia się samo po wgraniu, albo kliknij **Run workflow**.
4. Po zakończeniu (ok. 10–15 min) pobierz artefakt **MateoEQPro-VST3-Windows-x64** i rozpakuj.
5. Folder **Mateo EQ Pro.vst3** skopiuj do `C:\Program Files\Common Files\VST3\`.
6. W DAW zrób skan wtyczek. Wtyczka jest w kategorii **EQ**, producent **Mateo**.

Własne presety zapisują się w `Dokumenty\Mateo EQ Pro\Presets` (pliki `.meqpreset`), więc łatwo je skopiować na inny komputer.

## Pliki projektu

| Plik | Zawartość |
|---|---|
| `Source/EqDsp.*` | filtry (podwójna precyzja), pasma KEY, dynamika, LIVE MIDI, sekcja master |
| `Source/Analysis.*` | analizator FFT, wykrywanie tonacji, AI ASSIST |
| `Source/Presets.*` | presety fabryczne |
| `Source/PluginProcessor.*` | parametry, przetwarzanie, A/B, zapis stanu |
| `Source/PluginEditor.*`, `EqGraph.*`, `Panels.*`, `LookAndFeel.*` | interfejs |
| `tests/` | testy DSP, test zrzutów ekranu i test ładowania VST3 jak w DAW (budują się tylko z `-DMATEO_BUILD_TESTS=ON`) |
