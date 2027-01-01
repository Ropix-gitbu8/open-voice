# Open Voice

Open-source VST3 voice cleanup plugin for Elgato Wave Link and other VST3 hosts.

Wave Link on Windows loads audio effects from:

`C:\Program Files\Common Files\VST3`

Drop `OpenVoice.vst3` there, restart Wave Link, then add **Open Voice** from a channel's effects list.

Open Voice is an independent project. It is not affiliated with Elgato, Corsair, or ai-coustics.

## What it does

- Neural noise suppression with Xiph RNNoise
- Keyboard-click reduction and a speech gate for pauses
- Light voice presence shaping so speech stays forward
- One **Focus** slider

Processing stays on this PC.

## Install

1. Build the plugin, or use a release bundle if one is published.
2. Run `Install-OpenVoice.ps1` and approve the administrator prompt.
3. Restart Wave Link.
4. Open an input channel, add an effect, and choose **Open Voice**.

You can also copy `dist\OpenVoice.vst3` into `C:\Program Files\Common Files\VST3` yourself.

## Build

Clone with submodules:

```powershell
git clone --recursive https://github.com/Ropix-gitbu8/open-voice.git
cd open-voice
```

Then fetch the RNNoise model and apply the MinGW SDK patch:

```powershell
.\scripts\prepare-deps.ps1
```

Install CMake and a MinGW-w64 toolchain, or place a portable copy under `tools\`. Then:

```powershell
.\build.ps1
```

## License

Open Voice is MIT licensed. See `LICENSE` and `NOTICE`.

RNNoise is BSD licensed. The VST 3 SDK is MIT licensed. VST is a trademark of Steinberg Media Technologies GmbH.
