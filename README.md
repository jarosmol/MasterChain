# MasterChain – mastering plugin (VST3) pre Cubase

Reťazec: **EQ → 3-pásmový kompresor → saturácia → stereo/mono basy → limiter s lookahead** + meranie hlasitosti **LUFS** (EBU R128) a tlačidlo **Match target**, ktoré nastaví hlasitosť na cieľ (napr. −14 LUFS pre Spotify/YouTube) + **spektrálny analyzér** (vstup vs. výstup, krivka EQ, deliace frekvencie multibandu).

![MasterChain](screenshot.png)

## 0. Najjednoduchšie: stiahni hotový plugin

Pri každej zmene kódu GitHub automaticky zostaví plugin pre Windows aj macOS:

1. Na GitHube otvor záložku **Actions** → posledný úspešný beh **Build plugin**.
2. Dole v časti **Artifacts** stiahni `MasterChain-VST3-Windows` alebo `MasterChain-VST3-macOS`.
3. Rozbaľ (vo vnútri je ďalší zip s `MasterChain.vst3`) a pokračuj krokom **3. Inštalácia do Cubase**.

Keď vytvoríš tag začínajúci na `v` (napr. `v0.2.0`), zostavené zipy sa pridajú aj do sekcie **Releases**.

> macOS: plugin nie je podpísaný Apple certifikátom. Po skopírovaní spusti v Termináli
> `xattr -cr ~/Library/Audio/Plug-Ins/VST3/MasterChain.vst3`, inak ho Cubase nenačíta.

Kroky 1–2 nižšie potrebuješ iba vtedy, keď chceš plugin zostavovať sám na svojom počítači.

## 1. Čo treba nainštalovať (raz)

**Windows**
- [Visual Studio 2022 Community](https://visualstudio.microsoft.com/) – pri inštalácii zaškrtni **„Desktop development with C++“**
- [CMake](https://cmake.org/download/) (pri inštalácii zvoľ „Add CMake to PATH“)
- [Git](https://git-scm.com/)

**macOS**
- Xcode (App Store) a potom v Termináli: `xcode-select --install`
- CMake: `brew install cmake` (alebo inštalátor z cmake.org)

## 2. Zostavenie

Rozbaľ priečinok `MasterChain`, otvor v ňom terminál (Windows: PowerShell) a spusti:

**Windows**
```
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

**macOS**
```
cmake -B build -G Xcode
cmake --build build --config Release
```

Prvé zostavenie trvá niekoľko minút (CMake si stiahne JUCE framework).

Výsledok:
- `build/MasterChain_artefacts/Release/VST3/MasterChain.vst3` – plugin
- `build/MasterChain_artefacts/Release/Standalone/` – samostatná aplikácia na rýchle vyskúšanie

## 3. Inštalácia do Cubase

Celý priečinok `MasterChain.vst3` skopíruj do:
- **Windows:** `C:\Program Files\Common Files\VST3\`
- **macOS:** `~/Library/Audio/Plug-Ins/VST3/`

V Cubase: **Studio → VST Plug-in Manager →** ikona obnovenia (Rescan). Plugin nájdeš pod názvom *MasterChain* (kategória Mastering).

## 4. Ako ho používať

1. Vlož ho na **Stereo Out** ako **posledný insert**, ideálne do post-fader slotu (7 alebo 8), aby za limiterom už nič nemenilo hlasitosť.
2. Mix by mal mať pred pluginom rezervu: špičky približne −6 až −3 dBFS.
3. **EQ:** jemné zásahy (±1–3 dB). Low Cut 20–30 Hz odstráni subsonické hučanie.
4. **Multiband:** zníž *Thresh* daného pásma, kým jeho meter neukazuje 1–3 dB redukcie. Ratio 1.5–2:1 „zlepí“ mix, vyššie hodnoty už stláčajú výrazne. *Makeup* jednotlivých pásiem funguje zároveň ako tonálny ekvalizér.
5. **SAT:** pridá teplo a hustotu. Drive okolo 3–6 dB, Mix 20–50 %.
6. **STEREO:** *Mono Bass* okolo 100–150 Hz spevní basy (odporúčané). *Width* nad 120 % používaj opatrne a kontroluj mono kompatibilitu.
7. **Hlasitosť:** prehraj celý song (alebo aspoň najhlasnejší refrén) a stlač **Match target**. Plugin nastaví *Gain* do limitera. Prehraj song znova a ak treba, stlač tlačidlo ešte raz.
8. *Lim* meter by pri bežnej hudbe nemal ukazovať trvale viac než 3–4 dB. Ak ukazuje, je cieľ príliš hlasný pre daný mix.

**Analyzér:** sivá plocha = signál na vstupe, modrá = výsledok na výstupe, žltá krivka = nastavenie EQ (stupnica ±12 dB vpravo), oranžové čiarkované čiary = deliace frekvencie multibandu. Spektrum je zobrazené so sklonom 4.5 dB/oktávu, takže vyvážený mix vyzerá zhruba vodorovne. Ak výšky alebo basy výrazne trčia či padajú, vieš, kam siahnuť.

**Odporúčané ciele:** Spotify/YouTube −14 LUFS · Apple Music −16 · SoundCloud/klub −9 až −8 · Ceiling −1 dB.

Všetky nastavenia sa ukladajú s Cubase projektom. Dvojklik na gombík ho vráti na predvolenú hodnotu. Každá sekcia má vlastný vypínač (štvorček vpravo hore), takže môžeš porovnávať zapnuté a vypnuté.

## Technické poznámky
- Latencia: 2 ms (lookahead limitera), Cubase ju automaticky kompenzuje.
- Crossovery: Linkwitz-Riley 24 dB/okt. Pri vypnutej kompresii je súčet pásiem frekvenčne plochý.
- Limiter počíta so vzorkovými špičkami, nie s true-peak. Preto je predvolený Ceiling −1 dB.
- Ak zostavenie skončí chybou, pošli mi text chyby.
