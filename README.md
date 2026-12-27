<div align="center">

<img src="docs/images/icon.png" width="104" alt="MouseDoctor icon">

# MouseDoctor

### Your mouse isn't dead yet.

Scrolling that jumps backwards, clicks that fire twice, drags that let go.<br>
MouseDoctor fixes them in software, for free.

<a href="https://github.com/EdenovaGames/MouseDoctor/releases/latest/download/MouseDoctor-Setup.exe"><img src="docs/images/download.en.svg" width="330" alt="Download MouseDoctor for Windows"></a>

[![version](https://img.shields.io/github/v/release/EdenovaGames/MouseDoctor?style=flat-square&label=version&color=1fd98a&labelColor=14201b)](https://github.com/EdenovaGames/MouseDoctor/releases/latest)
![Windows 10 | 11](https://img.shields.io/badge/Windows-10%20%7C%2011-1fd98a?style=flat-square&labelColor=14201b)
[![license](https://img.shields.io/badge/license-GPL--3.0-1fd98a?style=flat-square&labelColor=14201b)](LICENSE)
[![Discord](https://img.shields.io/badge/Discord-join-1fd98a?style=flat-square&labelColor=14201b)](https://discord.gg/y9m83Y4SRe)

**English** · [한국어](README.ko.md)

<br>

<img src="docs/images/demo.en.gif" width="800" alt="The same scroll shown twice. With a worn-out wheel the page keeps jumping up. With MouseDoctor it moves steadily down.">

<sub>The page is an illustration. Its movement is what MouseDoctor really sent out for the same faulty wheel signals.</sub>

</div>

## Which one is yours?

| What happens | What fixes it | At first |
|:--|:--|:-:|
| 🔃 You scroll down and the page **jumps up** | **Wheel jump fix** learns how your wheel behaves | On |
| 🖱️ One click **counts as two** | **Double-click fix**, with an automatic or manual limit (0.006–0.120 s) | On |
| ✋ Dragged items **drop midway** | **Dropped drag fix** bridges short breaks | Off |
| 🎯 The pointer **shakes or leaps** | **Pointer shake fix** | Off |
| 🐢 Scrolling is **too slow or too fast** | **Scroll speed** from 25% to 400% | 100% |
| 🚫 A side or middle button is **broken** | **Button roles** gives its job to another button | Default |

## Watch your wheel being fixed

<div align="center">
<img src="docs/images/wheel.en.gif" width="800" alt="Live graph in the app: false wheel signals in red, corrected scrolling in green">
</div>

**Red** marks the false signals your mouse sends. **Green** is the scrolling you actually get. Both are drawn live while you scroll.

## Not sure what's wrong? Run the diagnosis

<div align="center">
<img src="docs/images/diagnosis.en.gif" width="800" alt="Choosing symptoms, testing the wheel and the buttons, and getting settings that suit the mouse">
</div>

Tick what bothers you, then scroll and click as asked. MouseDoctor picks the settings that suit your mouse, and one button undoes them all.

## Make it yours

<div align="center">
<img src="docs/images/tour.en.gif" width="800" alt="Home screen, scroll speed, light and dark themes, and switching the language">
</div>

Everything is on one screen, in a light or dark theme, in English or Korean.

## Install in a minute

1. **[Download the installer](https://github.com/EdenovaGames/MouseDoctor/releases/latest/download/MouseDoctor-Setup.exe)** and run it. No administrator rights are needed.
2. Press <kbd>Install</kbd>, then <kbd>Done</kbd>.
3. Follow the short guide. The diagnosis opens when it ends.

> [!IMPORTANT]
> The installer is not code-signed yet, so Windows may say **"Windows protected your PC"**. To continue, choose <kbd>More info</kbd>, then <kbd>Run anyway</kbd>.

> [!TIP]
> Closing the window keeps MouseDoctor working in the tray. Right-click the tray icon to quit.

## How it tells a fault from you

```mermaid
flowchart LR
    A([Wheel signal]) --> B{Same way as<br>you are scrolling?}
    B -- Yes --> C[Passes at once]
    B -- No --> D{Does it keep<br>coming?}
    D -- No --> E[False signal<br>The page does not jump back]
    D -- Yes --> F[Real change of direction<br>Follows from the 2nd notch]
```

One reversed signal could be a fault, or you changing your mind. MouseDoctor ignores it, so the page neither jumps back nor drifts the old way, and follows the new direction as soon as a second one arrives. The more you scroll, the better it learns your wheel. If your wheel rarely jumps, even the first notch goes straight through. The method and measurements are in [docs/ALGORITHM.md](docs/ALGORITHM.md) (Korean).

## Good to know

<details>
<summary><b>Is my data sent anywhere?</b></summary>
<br>

No. MouseDoctor has no network code. It keeps only the timing and direction of wheel notches and the timing of recent quick clicks, on your PC. Wheel records are deleted once they have been learned from. The website and Discord links open in your browser.

</details>

<details>
<summary><b>What can't it fix?</b></summary>
<br>

- A button that sends no signal at all.
- Very severe wheel faults may still show through. Try cleaning or repairing the wheel.
- If you reverse direction mid-scroll, the first notch is ignored on a wheel that jumps.
- Games that read the mouse directly (Raw Input) may not be affected.
- It does not work while a window running as administrator is active. This is a Windows security rule.

</details>

<details>
<summary><b>How do I update or uninstall it?</b></summary>
<br>

To update, run the new installer. Your settings are kept. To uninstall, use Windows **Settings > Apps > Installed apps**.

</details>

<details>
<summary><b>Which Windows versions work?</b></summary>
<br>

64-bit Windows 10 or 11. It has been tested on Windows 11.

</details>

<details>
<summary><b>How do I build it from source?</b></summary>
<br>

You need Visual Studio 2022 or its Build Tools, with the C++ tools. There is nothing else to download.

```
build.bat            → MouseDoctor.exe
build_setup.bat      → dist\MouseDoctor-Setup.exe
```

Code layout, tests and how to add a language are in [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) (Korean).

</details>

## License

Copyright (C) 2026 Edenova Games. The code is released under the [GNU GPL 3.0](LICENSE), without any warranty. You may use, change and share it. If you distribute a changed version, you must publish its source under the same license.

The names "마우스닥터", "MouseDoctor" and "Edenova Games" and the app icon (`src/icon`, `src/app.ico`, `src/off.ico`, `docs/images/icon.png`, and the same logo drawn inside the app) are not covered. Please use a different name and icon for changed versions. Unmodified copies may keep them.

The program includes the Microsoft C++ Standard Library, Copyright (c) Microsoft Corporation, under the [Apache License 2.0 with LLVM Exceptions](src/licenses/microsoft-stl.txt).

<div align="center">
<br>

<a href="https://github.com/EdenovaGames/MouseDoctor/releases/latest/download/MouseDoctor-Setup.exe"><img src="docs/images/download.en.svg" width="330" alt="Download MouseDoctor for Windows"></a>

[Changelog](CHANGELOG.md) · [Website](https://edenovagames.com/) · [Discord](https://discord.gg/y9m83Y4SRe) · edenovagames@gmail.com

</div>
