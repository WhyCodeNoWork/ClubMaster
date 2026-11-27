# ClubMaster — one-screen mastering for House & EDM

A VST3 mastering plugin for FL Studio. Put it on the **Master** channel, pick a style, then adjust four big knobs.

**Signal chain:** Low Cut → Bass/Air tone shelves → 3-band auto-threshold compressor (Punch) → Stereo Width with Bass Mono → Warmth saturation → Loudness → look-ahead **true-peak limiter** → Output. A K-weighted LUFS meter and level meters are built in.

---

## 1. Get the plugin (pick ONE route)

### Route A — no programming tools needed (recommended): build it in the cloud, free
1. Create a free account at https://github.com and click **New repository** (name it `ClubMaster`, keep it Private if you like).
2. On the new repository page click **uploading an existing file**, and drag in **everything inside this ClubMaster folder** (including the hidden `.github` folder — if your file explorer hides it, enable "Show hidden files"). Click **Commit changes**.
3. Click the **Actions** tab. A workflow called **Build ClubMaster** starts automatically (takes about 5–10 minutes; the first run downloads the JUCE framework).
4. When it shows a green check, open the run and scroll to **Artifacts**. Download **ClubMaster-VST3-Windows**. Unzip it — you get a folder named `ClubMaster.vst3`.

### Route B — build it on your own Windows PC
1. Install **Visual Studio 2022 Community** (free) with the workload **"Desktop development with C++"**, and **CMake** (https://cmake.org) plus **Git**.
2. Open *x64 Native Tools Command Prompt for VS 2022*, then:
   ```
   cd path\to\ClubMaster
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release
   ```
3. Your plugin is at `build\ClubMaster_artefacts\Release\VST3\ClubMaster.vst3`.

---

## 2. Install in FL Studio (Windows)
1. Copy the whole **`ClubMaster.vst3`** folder to `C:\Program Files\Common Files\VST3\` (Windows will ask for admin permission).
2. Open FL Studio → **Options → Manage plugins**. Make sure `C:\Program Files\Common Files\VST3` is in the plugin search paths, then click **Find installed plugins** (use "Verify plugins" if asked).
3. Open the **Mixer**, click the **Master** channel, click an empty effect slot (the last one), and choose **ClubMaster** from the list (it's under *Installed → Effects → VST3*).
   Tip: right-click ClubMaster in the plugin list and add it to your favourites for next time.

*macOS:* download the macOS artifact, unzip, copy `ClubMaster.vst3` to `/Library/Audio/Plug-Ins/VST3/`. Because the build is unsigned, run `xattr -cr /Library/Audio/Plug-Ins/VST3/ClubMaster.vst3` once, then rescan in FL Studio.

---

## 3. How to use it (2-minute workflow)

**Before you start**
- Put ClubMaster **last** on the Master channel and **remove other limiters/maximizers** from the Master (Fruity Limiter, Maximus, etc.).
- Leave headroom: before mastering, turn your Master fader/mix down so your loudest peaks hit about **−6 dB**. Don't master a mix that is already clipping.

**Steps**
1. Click the preset box and choose the closest **style** (House, Deep House, Tech House, Bass House, EDM, Festival…). That sets everything to a sensible starting point.
2. Play the loudest, busiest section of the track (the drop). Turn **LOUDNESS** up until it matches your reference tracks. Watch the number at the top right: it shows short-term **LUFS** (higher = louder, e.g. −9 is louder than −12). Club/DJ-oriented tracks are often around −8 to −10 LUFS; streaming services turn louder tracks down, so there's little to gain beyond that. Check against a reference track you like, not just the number.
3. **PUNCH** tightens and glues the mix. If the kick feels weak or the mix feels loose, raise it. If the track sounds squashed or the groove stops breathing, lower it.
4. **WARMTH** adds gentle saturation. More = fuller and thicker; too much = fuzzy.
5. **WIDTH**: 100% leaves the stereo image alone; 110–130% opens up pads and hats. **Bass Mono** (top bar) keeps everything under 120 Hz centred so the kick and bass hit hard on a club system.
6. Fine tune (bottom panel): **Bass** and **Air** are broad tone controls (+/- a dB or two is plenty). **Low Cut** removes inaudible rumble. **Release** — shorter is louder/punchier, longer is smoother. **Ceiling** −1.0 dB is a safe default (leaves room for MP3/streaming conversion). Double-click any knob to reset it.
7. The meters on the right: **OUT** = output peak (turns amber near 0 dB), **LIMIT** = how many dB the limiter is pulling down, **PUNCH** = how much the compressor is working. If LIMIT regularly shows more than ~6 dB, you're pushing hard: lower Loudness a bit or fix the mix (kick vs. bass level is the usual culprit).
8. **Bypass** is for A/B comparison. It is not loudness-matched, so louder always sounds "better" at first — compare after turning Loudness down to match level.

**Exporting:** In FL Studio use **File → Export → WAV**, 24-bit (or 16-bit with dither if you're going to CD), and leave FL's own master limiting off. The plugin reports its small delay (~5 ms) to FL Studio so it exports in time.

---

## 4. Good to know
- The preset values are sensible starting points, not magic; mastering still depends on the mix. A bad mix won't be fixed by the plugin.
- The engine runs at your project's sample rate with no oversampling on the Warmth stage; at very high Warmth settings, a little aliasing is theoretically possible. Normal settings are fine.
- Developer notes: `Source/MasterDSP.h` is the whole audio engine (no JUCE dependency). `python3 tests/run_tests.py` compiles it and runs automatic checks (true-peak ceiling, latency-matched bypass, bass-mono, width, neutral transparency, silence safety).
