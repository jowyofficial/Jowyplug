# SoundMatch Synth

En synt med presetbibliotek i formaten **AU (Logic Pro)**, **VST3** och **Standalone**.
Den kan **återskapa ett ljud från en befintlig låt**: du drar in ett ljudklipp,
markerar en ton och trycker på **MATCH SOUND**. Synten ställer då in sig själv
så att den låter som originalet, och sedan kan du spela ljudet på klaviaturen.

![SoundMatch Synth](docs/screenshot.png)

## Funktioner

**Synt**
- 2 wavetable-oscillatorer (Sine, Triangle, Saw, Square, Pulse och *Matched*),
  med oktav, halvton, fininställning, nivå, unison (upp till 7 röster) och detune.
  Oscillatorerna är bandbegränsade, så ljudet får ingen aliasing.
- Sub-oscillator och brus
- Filter: LP 12, LP 24, HP och BP, med resonans, envelope-mängd, keytracking och drive
- Separata ADSR-envelopes för filter och volym
- LFO med 5 vågformer, som kan styra tonhöjd, filter och volym.
  Modhjulet ger vibrato och pitch bend ±2 halvtoner.
- Effekter: chorus, delay och reverb
- 16 röster polyfoniskt

**Presetbibliotek**
- 24 fabrikspresets (Bass, Lead, Keys, Pad, Pluck, Brass). De syns även i
  Logics egen presetmeny.
- Spara egna presets med **Save**. Ett preset sparar också den matchade vågformen.
  Egna presets hamnar i `~/Library/Audio/Presets/SoundMatch Audio/SoundMatch Synth/`
  och kan kopieras mellan datorer.

**Sound Match** – detta analyseras i klippet:

| Vad | Blir i synten |
|---|---|
| Tonhöjd (YIN-algoritmen) | Grundton och fininställning |
| Övertonsspektrum (upp till 64 övertoner) | En egen *Matched*-vågform på OSC 1 |
| Volymkurva | Amp-ADSR (attack, decay, sustain, release) |
| Hur klangen mörknar över tid | Lågpassfilter och filter-envelope |
| Brus mellan övertonerna | Brusnivå |
| Vibrato | LFO → pitch (hastighet och djup) |
| Stereobredd | Chorus |

Ljud utan tydlig tonhöjd, som hi-hats och andetag, återskapas som filtrerat brus.

## Så återskapar du ett ljud från en låt

1. Lägg SoundMatch Synth på ett instrumentspår i Logic.
2. Dra in en ljudfil (WAV, AIFF, MP3, FLAC eller M4A) på vågformsytan, eller klicka på **Load audio…**.
3. **Dra över vågformen och markera en enda ton.** Det är det viktigaste steget.
4. Lyssna på originalet med **Play original**.
5. Tryck på **MATCH SOUND**. Analysrutan visar vilken ton du ska spela för att
   få originalets tonhöjd.
6. Finjustera med rattarna och spara med **Save**.

**Tips för bäst resultat:** analysen fungerar bäst när ljudet hörs ensamt.
- Hitta ett ställe i låten där ljudet spelar själv, till exempel i ett intro eller break.
- Eller dela upp låten i stems först, med till exempel *Stem Splitter* i Logic Pro 11,
  Demucs eller en liknande tjänst, och analysera sedan bara den stem som innehåller ljudet.
- En lång, utdragen ton ger bättre resultat än en kort ton i ett snabbt riff.

Mappen **Example clips** innehåller fyra AIFF-klipp att öva med:
en lead med vibrato, en pluck, en orgel och en brusträff.

Resultatet blir en **approximation**. Analysen fångar klangfärg,
envelope, filtersvep och vibrato, men inte ljud med starkt varierande klang,
som FM-ljud eller ljud med kraftig modulering. Det matchade ljudet är en bra startpunkt
att finjustera från.

## Installera i Logic Pro (macOS)

1. Gå till repots **Actions**-flik → senaste körningen av **Build plugin** → ladda ner
   **SoundMatchSynth-macOS**. Om du har taggat en version (till exempel `v1.0.0`) finns
   filen även under **Releases**.
2. Packa upp zip-filen. Den innehåller ytterligare en zip, som du också packar upp.
3. Högerklicka på **Install SoundMatch Synth.command** och välj **Öppna**.
   Högerklicket behövs eftersom pluginen inte är signerad med ett Apple Developer-certifikat.
   Om macOS ändå blockerar skriptet, öppna Terminal och kör:
   ```bash
   bash ~/Downloads/SoundMatch\ Synth/Install\ SoundMatch\ Synth.command
   ```
4. Starta om Logic. Du hittar pluginen i instrumentplatsen under
   **AU Instruments → SoundMatch Audio → SoundMatch Synth**.

Om Logic inte visar pluginen: gå till **Logic Pro → Settings → Plug-in Manager**,
markera SoundMatch Synth och klicka på **Reset & Rescan Selection**.

Pluginen byggs som en Universal Binary och fungerar därför på både Apple Silicon och Intel-Macar
(macOS 11 eller senare).

## Bygga själv

GitHub Actions bygger automatiskt vid varje push till `main`, både för macOS
och Windows. Bygget kör även testprogrammet och Apples AU-validering (`auval`).

Lokalt på en Mac (kräver Xcode Command Line Tools och CMake):

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DSOUNDMATCH_COPY_AFTER_BUILD=ON
```

```bash
cmake --build build --config Release --parallel
```

Med `SOUNDMATCH_COPY_AFTER_BUILD=ON` kopieras pluginen direkt till
`~/Library/Audio/Plug-Ins`.

Testerna körs med `-DSOUNDMATCH_BUILD_TESTS=ON` och sedan
`./build/SoundMatchTests_artefacts/Release/SoundMatchTests Examples`.

## Projektstruktur

| Fil | Innehåll |
|---|---|
| `Source/SoundAnalyzer.*` | Ljudanalysen: tonhöjd, övertoner, envelope, filter, vibrato och stereo |
| `Source/SynthVoice.*`, `DSP.h`, `Wavetable.h` | Syntmotorn |
| `Source/PluginProcessor.*` | Effekter, state, matchningsflödet och uppspelning av originalet |
| `Source/PluginEditor.*` | Gränssnittet |
| `Source/FactoryPresets.cpp` | Fabriksbiblioteket. Lägg till egna presets här. |
| `Tests/TestMain.cpp` | Tester som också skapar exempelklippen |

## Licens

Pluginen är byggd med [JUCE](https://juce.com) 8. JUCE är gratis under AGPLv3 för
öppen källkod och för personligt bruk. Om du vill sälja pluginen med stängd källkod
behöver du en JUCE-licens.
