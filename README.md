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
| 🔃 You scroll down and the page **jumps up** | **Wheel jump fix** filters out the false signals, in three strengths | On |
| ⏩ One notch **scrolls twice** | The same **Wheel jump fix** drops notches that were read twice | On |
| 🖱️ One click **counts as two** | **Double-click fix**, with an automatic or manual limit (0.006–0.120 s) | On |
| ✋ Dragged items **drop midway** | **Dropped drag fix** bridges short breaks | Off |
| 🎯 The pointer **shakes or leaps** | **Pointer shake fix** | Off |
| 🐢 Scrolling is **too slow or too fast** | **Scroll speed** from 25% to 400% | 100% |
| 🚫 A side or middle button is **broken** | **Button roles** gives its job to another button | Default |

## Watch your wheel being fixed

<div align="center">
<img src="docs/images/wheel.en.gif" width="800" alt="Live graph in the app: false wheel signals in red, corrected scrolling in green">
</div>

**Red** marks the signals MouseDoctor filtered out. **Green** is the scrolling you actually get. Both are drawn live while you scroll.

There are three strengths. Start with **Normal**, and switch to **High** if the wheel still jumps.

| Strength | Jumps stopped | Change of direction | Good for |
|:--|:-:|:-:|:--|
| Low | about 50% | 0.09 s | A wheel that jumps now and then, if you change direction a lot |
| **Normal** (at first) | about 80% | 0.17 s | Most jumping wheels |
| High | about 90% | 0.28 s | A badly worn wheel that jumps often |

<sub>Measured on 5,602 notches from one worn wheel. Your mouse may differ.</sub>

**It learns your wheel.** At first MouseDoctor treats the wheel as a jumping one. After about 40 changes of direction, a healthy wheel usually turns from the first notch. If you use several mice, each one is learned and corrected on its own.

## Not sure what's wrong? Run the diagnosis

<div align="center">
<img src="docs/images/diagnosis.en.gif" width="800" alt="Choosing symptoms, testing the wheel and the buttons, and getting settings that suit the mouse">
</div>

Tick what bothers you, then scroll and click as asked. MouseDoctor picks the settings that suit your mouse, and one button undoes them all.

## Make it yours

<div align="center">
<img src="docs/images/tour.en.gif" width="800" alt="Home screen, scroll speed and acceleration, and giving a button a new role">
</div>

The home screen shows every fix at a glance. From there you can set the scroll speed or give a button a new role. Light and dark themes and the language (English or Korean) are in **Settings**.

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
    D -- Yes --> F[Real change of direction<br>Follows the new way]
```

One reversed signal could be a fault, or you changing your mind. MouseDoctor ignores it, so the page neither jumps back nor drifts the old way, and usually follows the new direction from the second one. Once a wheel proves healthy, it usually follows from the first one. The method and measurements are in [docs/ALGORITHM.md](docs/ALGORITHM.md) (Korean).

## Good to know

<details>
<summary><b>Is my data sent anywhere?</b></summary>
<br>

No. MouseDoctor has no network code. It keeps your settings, the fix counts, the state of each wheel and the timing of recent quick clicks, on your PC. Wheel movements are not stored, unless you save a diagnostic log yourself. The website and Discord links open in your browser.

</details>

<details>
<summary><b>What can't it fix?</b></summary>
<br>

- A button that sends no signal at all.
- Very severe wheel faults may still show through. Set the strength to High, or clean the wheel.
- On a jumping wheel, if you reverse direction mid-scroll, the first notch is ignored. After a short pause, the first notch counts.
- Notches read twice during fast scrolling look just like real ones, so they stay.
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

The way of telling false wheel signals apart comes from [WheelScrollFixer](https://github.com/MeteAvci/WheelScrollFixer), with changes. Copyright (c) 2025 Me the Tech, [MIT License](src/licenses/wheelscrollfixer.txt).

The program includes the Microsoft C++ Standard Library, Copyright (c) Microsoft Corporation, under the [Apache License 2.0 with LLVM Exceptions](src/licenses/microsoft-stl.txt).

<div align="center">
<br>

<a href="https://github.com/EdenovaGames/MouseDoctor/releases/latest/download/MouseDoctor-Setup.exe"><img src="docs/images/download.en.svg" width="330" alt="Download MouseDoctor for Windows"></a>

[Changelog](CHANGELOG.md) · [Website](https://edenovagames.com/) · [Discord](https://discord.gg/y9m83Y4SRe) · support@edenovagames.com

</div>
