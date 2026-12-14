# CLAUDE.md – kontext projektu MasterChain / Jablko Noci

Tento súbor je pamäť projektu. Prečítaj ho celý, skôr než začneš čokoľvek robiť. Na konci práce ho aktualizuj: stav, rozhodnutia, otvorené úlohy.

## Používateľ a komunikácia

- **Jazyk: slovenčina.** Odpovedaj po slovensky. Kód a komentáre v kóde môžu byť bez diakritiky, UI pluginu je po anglicky (štandard v audio svete).
- Používateľ: GitHub `jarosmol` (vo Windows profil „Jaroska“). Hrá v kapele **Jablko Noci**, nahráva ju sám v Cubase. Nie je profesionálny programátor, preto vysvetľuj prakticky a krok za krokom.
- Repo `jarosmol/masterchain` vytvoril používateľ sám. Claude v tomto prostredí nevie zakladať nové repozitáre, vie len pushovať do existujúcich.

## Kapela a nahrávacie zariadenie

Údaje sú z rozhovoru a z projektu `DEFAULT-XAIR.cpr` (stav k 2026-11-19).

- **DAW:** Cubase **Elements** 15.0.5, Windows 11. Projekty sú v `D:\Cubase Projects\Jablko Noci\`.
- **Rozhranie:** Behringer **XR18** cez ovládač X-AIR ASIO, 48 kHz. Projekt bol na **16 bitoch**, odporučil som prejsť na 24 bitov. Buffer 512.
- **Nástroje:** akustické bicie; el. gitara Fender Jaguar cez akustické kombo Marshall AS100D (nahráva sa line out); el. basa cez Fender Rumble (line out); stage piano Roland; Analog Lab Pro na notebooku (cez M-Audio 2x2); spevácke mikrofóny; dychy (priečna flauta, klarinet, tenor sax).
- **Ľudia** (odvodené z názvov stôp, nepotvrdené): Kuba (spev, gitara), Jaroska (gitara, dychy, ide o mikrofón „Jaroska Spev“), Ondra (spev).

### Vstupy XR18 → stopy v Cubase (šablóna DEFAULT-XAIR.cpr)

| XR18 vstup | Stopa | Poznámka |
|---|---|---|
| 1 | Jaroska Gitara | |
| 2 | Basa | VSTDynamics „Brutal Dance Bass“ |
| 3 | Kopak | |
| 4 | Hi Hat - Crach | channel EQ má +18 dB low shelf na 187 Hz (podozrivé) |
| 5 | Prechod | Gate |
| 6 | Kotel | Gate |
| 7 | Ride | |
| 8 | Rytmicak | |
| 9/10 stereo | Analog Lab | výstup notebooku → M-Audio 2x2 → XR18 |
| 13 | Ondra Spev | |
| 14 | Jaroska Spev | **v skutočnosti hlavne dychy**; high cut −24 dB od 5,9 kHz (zle pre dychy) |
| 15 | Kuba Gitara | |
| 16 | Kuba Spev | |
| 16 (!) | Kopak (D) | **chyba**: má rovnaký vstup ako Kuba Spev, správne má byť 3 |
| 17/18 stereo | Piano | Roland |

Bicie idú do skupiny **Bici** (Compressor „Funky Drums“ + Maximizer „Drum Buss Enhancer“), všetko ostatné do **Stereo Out**. Na Stereo Out je VintageCompressor „Rock Master“ a Maximizer „Pop Master“, ktoré sa majú nahradiť MasterChainom. RoomWorks SE je ako insert na 4 stopách, odporučil som jeden spoločný reverb na FX kanáli.

**Postup úpravy šablóny** je spísaný v Claude dokumente „Jablko Noci – úprava nahrávacej šablóny v Cubase“: https://claude.ai/artifact/UE2H4HyFXTs5BRiY1iCCbf
Obsahuje 24 bitov, opravu Kopak (D), 3 dychové stopy na vstupe 14 (Sax/Klarinet/Flauta), Analog Lab, FX reverb so sendmi, MasterChain na Stereo Out a uloženie šablóny.

Otvorená otázka k dokumentu: spieva Jaroska niekedy aj do mikrofónu na vstupe 14?

### Čítanie .cpr súborov

`tools/cpr_inspect.py projekt.cpr` vypíše stopy, fadery, vstupy a výstupy, inserty s presetmi a channel EQ. Formát je popísaný v hlavičke skriptu (reverse engineering, Cubase 15). Hodnoty parametrov vnútri pluginov (binárny VST3 stav) **nečíta**. Mapovanie typov EQ bandov je len odhad. **Zapisovať do .cpr nesnaž**, je to binárny formát a hrozí poškodenie projektu. Úpravy rob cez návod pre používateľa.

## Plugin MasterChain

VST3 mastering plugin (JUCE 8.0.4, C++17, CMake), určený na Stereo Out v Cubase.

**Reťazec spracovania:** vstupný gain → EQ (low cut, low shelf, mid peak, high shelf) → 3-pásmový kompresor (Linkwitz-Riley 24 dB/okt, allpass kompenzácia, linkovaný stereo detektor, soft knee 6 dB) → saturácia (tanh, Drive + Mix) → stereo šírka (M/S) + Mono Bass (HPF 4. rádu na side signáli) → lookahead limiter (2 ms; klzavé minimum + box filter + release; garantovane nepretečie strop) → LUFS meter (BS.1770: Momentary/Short-term/Integrated s gatingom) + analyzér.

**Súbory:**
- `Source/DSP.h`: celé DSP jadro **bez závislosti na JUCE** (Biquad RBJ, BandCompressor, LookaheadLimiter, LoudnessMeter, magnitudeDb). Dá sa testovať samostatne.
- `Source/PluginProcessor.*`: parametre (APVTS), spracovanie po vzorkách, atomické hodnoty pre GUI, `AnalyzerFifo` (lock-free FIFO pre analyzér).
- `Source/PluginEditor.*`: GUI 1264×620. Panely EQ / MULTIBAND / SAT / STEREO / GAIN-LIMIT, meter LOUDNESS, tlačidlá Reset meter a **Match target** (nastaví `limGain` o rozdiel cieľa a Integrated LUFS, potom resetuje meter; dá sa opakovať).
- `Source/SpectrumAnalyzer.*`: FFT 8192, Hann, logaritmická os 20 Hz – 20 kHz, sklon 4,5 dB/okt; zobrazuje vstup (sivo), výstup (modro), EQ krivku (žlto, ±12 dB) a crossovery (oranžovo).
- `tools/cpr_inspect.py`: čítač Cubase projektov (pozri vyššie).
- `tests/DSPTests.cpp` (bez JUCE) a `tests/PluginTests.cpp` (JUCE, offline: plochá odozva, Match target, render GUI do `gui.png`).

**ID parametrov** (nemeň ich, inak sa rozbijú uložené projekty): `inGain, eqOn, hpFreq, lowFreq, lowGain, midFreq, midGain, midQ, highFreq, highGain, mbOn, xLow, xHigh, lowThresh, midThresh, highThresh, lowRatio, midRatio, highRatio, lowMakeup, midMakeup, highMakeup, attack, release, satOn, drive, satMix, widthOn, width, monoFreq, limOn, limGain, ceiling, limRelease, targetLufs`. Plugin code `Mch1`, manufacturer `Mjst`.

### Zostavenie a testy

- **CI (GitHub Actions, `.github/workflows/build.yml`):** pri každom pushi na `main` sa zostaví VST3 pre Windows a macOS (universal) ako artifacty. Tag `v*` ich pripojí aj k Release. Prvý beh 2026-11-18 prebehol úspešne.
- **Lokálne (Windows/mac):** pozri README.md.
- **Linux sandbox (Claude):** chýbajú X11/ALSA dev hlavičky a nainštalovať ich nejde. Funguje toto:
  ```
  git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git /tmp/juce
  export CXXFLAGS="-DJUCE_USE_XRANDR=0 -DJUCE_USE_XINERAMA=0 -DJUCE_USE_XCURSOR=0 -DJUCE_USE_XSHM=0 -DJUCE_USE_XRENDER=0 -DJUCE_ALSA=0 -DJUCE_JACK=0"
  cmake -B /tmp/b -DJUCE_DIR=/tmp/juce -DMASTERCHAIN_TESTS=ON -DCMAKE_BUILD_TYPE=Release
  cmake --build /tmp/b -j8 --target MasterChainTests
  cd /tmp && stdbuf -o0 /tmp/b/MasterChainTests_artefacts/Release/MasterChainTests
  ```
  Flagy musia ísť cez **premennú prostredia** `CXXFLAGS`, nie cez `-DCMAKE_CXX_FLAGS`, inak ich nedostane juceaide. Premenná sa medzi príkazmi Bash nezachová, preto ju exportuj v tom istom príkaze. DSP test: `g++ -O2 -std=c++17 -ISource tests/DSPTests.cpp -o /tmp/dsptest && /tmp/dsptest`.
- **Očakávané výsledky testov:** LUFS sínusu s úrovňou −20 dBFS vychádza −20,0; výstup limitera max −1,000 dB pri strope −1; neutrálna odozva 0 až −0,85 dB (pokles −0,85 dB spôsobuje 20 Hz low cut pri 29 Hz); Match target dosiahne −14,0 LUFS na prvý pokus.
- Po zmene GUI vyrenderuj `gui.png` a pozri sa naň. Aktualizuj aj `screenshot.png`, ten je v README.

## Stav a známe problémy (2026-11-20)

1. **Na používateľovom Windows je plugin blokovaný.** Cubase hlási „Bad Image“, chyba `0xc0e90002`. Blokuje ho **Smart App Control**, lebo plugin nie je podpísaný. Unblock-File ani Reactivate nepomohli. Možnosti dostal: (A) vypnúť Smart App Control (nevratné bez resetu Windows), (B) podpisovanie cez Azure Trusted Signing (~10 $/mes., overenie identity) pridané do CI. **Používateľ sa zatiaľ nerozhodol.** V Cubase teda plugin ešte nebol reálne otestovaný.
2. Limiter počíta so vzorkovými špičkami (nie true-peak), preto je predvolený strop −1 dB.
3. Mapovanie typov EQ v `cpr_inspect.py` je len odhad.

## Nápady a otvorené úlohy

- [ ] Rozhodnutie o Smart App Control alebo podpisovaní (pri B: doplniť podpisovanie do CI).
- [ ] Spätná väzba z reálneho použitia v Cubase.
- [ ] Presety v plugine (napr. „Rock“, „Akustika“, „Hlasný klub“). Spomenuté, zatiaľ neurobené.
- [ ] True-peak limiter (oversampling 4×), voliteľne.
- [ ] Používateľ chce poslať MP3 nahrávky kapely. **Claude nevie hudbu počúvať**, vie ju len analyzovať ako signál (numpy/scipy/ffmpeg sú v sandboxe): LUFS, dynamika, spektrum, stereo, tempo/tónina, porovnanie s referenciou. Vie skladbu aj offline prehnať cez `Source/DSP.h` a poslať späť zmasterovanú verziu. Hovor o tom úprimne.
- [ ] Na webe sa kapelu „Jablko Noci“ nájsť nepodarilo (vyhľadávanie vracia českú kapelu Jablkoň). Ak treba, požiadaj o priame odkazy.

## História

- 2026-11-17: návrh a implementácia pluginu (DSP, GUI, LUFS, Match target), test build na Linuxe.
- 2026-11-18: spektrálny analyzér, GitHub Actions, push do `jarosmol/masterchain`, CI úspešné. Používateľ narazil na blokovanie zo strany Smart App Control.
- 2026-11-19: analýza `DEFAULT-XAIR.cpr` a dokument s postupom úpravy šablóny.
- 2026-11-20: CLAUDE.md, `tools/cpr_inspect.py`, testy v `tests/`.
- 2026-12-14: vydaná verzia **v0.1.0** (tag + GitHub Release so zipmi pre Windows a macOS, bez prihlásenia). Release vytvára workflow pri tagu `v*`. Artifacty z bežného pushu vyžadujú prihlásenie na GitHub.
