# Changelog

## 1.3.1 (2026-12-28)
- The contact email is now support@edenovagames.com.

## 1.3.0 (2026-12-28)
- False wheel signals are now told apart the way the open-source project WheelScrollFixer does it. Fewer jumps get through, most of all with the High strength.
- The three strengths now differ clearly. Low changes direction much faster. High lets the fewest jumps through, but changes direction later.
- The Manual wheel fix is gone, because its key clashed with shortcuts in other programs. If you used it, the wheel is now fixed automatically with the strength you chose.

## 1.2.0 (2026-12-28)
- Changing direction no longer pushes the page the old way first. The first reverse signal is ignored, and scrolling follows the new direction from the second notch.
- The "Keep moving when a reverse signal arrives" setting is gone, because it caused that push.
- New: Manual wheel fix. If Automatic still bothers you, choose Manual and the direction changes only when you press a key (F1 at first). Jumps never reverse the page. You can pick another key or a side button.
- MouseDoctor no longer learns from your wheel. Measurements showed it made no difference on a wheel that jumps. The old records are deleted, and wheel movements are no longer stored.
- The license window now also shows MouseDoctor's own license (GPL 3.0) and where to find the source code.
- Installing again in another language no longer sometimes leaves the old shortcut behind.

## 1.1.0 (2026-12-27)
- English is now supported. MouseDoctor follows your Windows language at first. You can change it in the settings or in the installer.

## 1.0.0 (2026-12-26)
The first version.
- Installer: installs, updates and uninstalls without administrator rights.
- Diagnosis: choose the problems you have, and each one is tested to find settings that suit your mouse. It can also find the right speed when scrolling is slow.
- Wheel jump fix: filters out signals that jump the wrong way and adapts to your mouse as you use it.
- Double-click fix: stops one click from counting as two. The time limit can be set in steps of 0.001 seconds.
- Dropped drag fix: keeps items from dropping while you drag them.
- Pointer shake fix: steadies a pointer that shakes or suddenly leaps.
- Scroll speed and button roles.
- Reset fix counts: choose which numbers of fixed and blocked signals go back to 0.
- Light and dark themes, and automatic start with Windows.
