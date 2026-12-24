# ClimaInk Live Display Simulator

Window to browse the ClimaInk screens on the computer, described in
[UI_DESIGN.md](UI_DESIGN.md). The code and the instructions are in
[simulator/](../simulator/README.md).

| Part | Status on 2026-12-24 |
|---|---|
| Standalone mode on Linux | **Implemented**. Manual test by the project owner passed on 2026-12-24 |
| ClimaInk screens | Dashboard, provisional and not approved yet. The other three are placeholders, marked as such in the image |
| Windows and macOS | Not tried |
| Hardware Live, graphic test mode | Not implemented |

 Points marked *proposal* are not requirements and need the
project owner's approval.

## Requirements

| Area | Requirement |
|---|---|
| Navigation | Clickable side arrows, keyboard arrows, number keys for direct access |
| Order | Cyclic: after the last screen comes the first, and the reverse |
| Position | Indicators of the current screen |
| Refresh | Manual virtual refresh |
| Export | PNG of the current screen |
| View | Zoom 1x, 2x, 3x and fit to window, without smoothing. Full-screen mode |
| Separation | All controls are outside the 800x480 monochrome framebuffer |
| Standalone mode | Navigation is immediate and independent of the physical refresh times |
| Hardware Live mode | Navigation command to the Developer firmware, without bypassing the protections of the physical display |
| Graphic test mode | Updates the virtual display only, never the panel. See [the rules](#graphic-test-mode) |
| Platforms | SDL, on Linux, Windows and macOS |

## Window

```text
+--------------------------------------------------------------------+
| [Classic] [ClimaInk]   last message                  | STANDALONE  |
+-----+------------------------------------------+-----+ Scenario    |
|     |                                          |     |  [frost]    |
|     |       800x480 framebuffer                |     |  [normal]   |
|  <  |       black and white, nothing added     |  >  |  ...        |
|     |                                          |     | Virtual     |
|     |                                          |     | refreshes   |
+-----+------------------------------------------+-----+  full: 1    |
| [1 Dashboard] [2 Weather Outlook] [3 ...] [4 ...]    |  partial: 2 |
| [Full refresh] [Partial] [PNG] [1x 2x 3x] [Labels]   |             |
+--------------------------------------------------------------------+
```

The separation is a rule of the program structure, not only of its appearance:

- The framebuffer is written only by the firmware renderer. The window reads it and never
  draws in it.
- The PNG is created from the framebuffer, not from the window. It is always 800x480, in
  black and white, at any zoom.
- The page counter of the ClimaInk layout, for example `1/4`, is part of the screen drawn by
  the firmware. The indicators of the window are separate and work also for Classic.

## Controls

| Action | Mouse | Keyboard |
|---|---|---|
| Previous, next screen | Side arrows | Left, Right |
| Direct access | Indicators | `1` Dashboard, `2` Weather Outlook, `3` Climate Observatory, `4` Garden Monitor |
| Layout, Classic or ClimaInk | Buttons | `L` |
| Scenario | List | Up, Down |
| Descriptive labels, only ClimaInk | Button | `D` |
| Virtual refresh, full or partial | Buttons | `R`, `P` |
| Save PNG | Button | `S` |
| Zoom, fit to window | Buttons | `+`, `-`, `0` |
| Move an image larger than the window | Drag | |
| Full screen | Button | `F11` or `F`, `Esc` to leave |
| Close | Window | `Ctrl+Q` |
| Graphic test mode, future | Button | `V` |

- Numbers work on the main keyboard and on the numeric keypad. `F` is needed because macOS
  can reserve `F11`.
- A number always means the same screen. Screens not implemented yet show a placeholder,
  marked in the image itself and without weather values.
- The window opens with the ClimaInk layout. Scenarios with data only for ClimaInk are gray
  in Classic.
- Descriptive labels are off when the window opens, as in the firmware settings of the future.
  The name of an exported PNG contains `labels` when they are on.
- With one screen, as in Classic, the arrows have no effect and the window says so.

**Zoom.** 1x, 2x, 3x and fit to window, always without smoothing. With 1x, 2x and 3x every
pixel is exact. Fit to window can use a fractional factor: some rows and columns are then
wider than others, so judge the details at a whole multiple. On a 1920x1080 monitor 2x, or
1600x960, leaves 160 pixels on each side for the arrows and 120 in height for the bars.

**PNG.** Saved in `simulator/out/`, already ignored by Git, with screen,
scenario and time in the name, for example `classic_dashboard_frost_20261224-101500.png`. It never
replaces a file and never writes in `expected/`: approved images change only with
`make update`. In Hardware Live a PNG can contain the real city and real measurements:
do not publish it without checking.

## Standalone mode

The board is not needed. Data comes from the scenarios.

- Changing screen shows the new image at once. No nominal refresh time, 5-minute interval or
  180-second limit is applied.
- Navigation does not count as a refresh of the panel, so the counters stay meaningful.
- The **virtual refresh** sends the current screen to the simulated UC8179 controller. The
  control area shows the type of refresh, the changed pixels, the counters and any incorrect
  use of the panel. It is also immediate.
- The virtual panel keeps the last refreshed image. After navigation the window shows
  "Panel: not refreshed", and the changed pixels are counted from that image.
- The first refresh is always full. After 5 partial ones in a row the window suggests a full
  one.
- "Full (fast)" is what the firmware does today. The complete refresh is not available in
  the driver, see [EPAPER.md](research/EPAPER.md).
- The rules of the future `DisplayScheduler` are tested separately, with the scenarios and
  their simulated time. Free navigation must not be mistaken for a test of those rules.

## Hardware Live mode

The window is connected to a real board with the **Developer firmware**, a separate build
that does not exist yet.

The window shows the framebuffer really generated by the ESP32, not one drawn by the
computer. Otherwise the two could differ without anyone noticing.

### Protection of the physical display

The window sends a **request**. The firmware decides.

```text
window --> "go to screen 2" --> Developer firmware --> DisplayScheduler --> panel
window <-- accepted / waiting 95 s / refused, reason <--------+
```

1. The command enters through the same path as the button: it has no privileges, and
   `DisplayScheduler` applies all its [rules](ARCHITECTURE.md#displayscheduler-rules).
2. There is no command to force a refresh, reset the counters or change the limits, not
   even in the Developer firmware.
3. The protections are in the firmware, never in the window: a defect or an old version of
   the window cannot damage the panel.
4. If several requests arrive while the panel must wait, only the last one is executed.
5. The window shows the answer and the remaining time. The indicators show the screen that
   is really on the panel, and separately the requested one.
6. The virtual refresh asks the board for its current framebuffer again. It never refreshes
   the panel.

Physical refreshes requested from the window are at least 180 s apart. The value is
provisional and subject to the panel specifications, see the
[questions for the manufacturers](research/VENDOR_QUESTIONS.md). Clicking in a
window is much faster and more frequent than pressing the button in front of the panel.

### Connection

*Proposal:* the USB serial port, already used for the diagnostics.

| Point | Consequence |
|---|---|
| One image is 48,000 bytes | About 4.2 s at the current 115,200 baud. A faster speed, simple compression or the native USB port are needed for a comfortable use |
| Opening the port can restart the board | The board supports automatic reset. The program must not activate it, because a restart also causes a refresh |
| The port accepts one program at a time | Hardware Live and the serial monitor cannot be used together |
| SDL has no serial port functions | A small part of code is needed for each operating system |
| Commands exist only in the Developer firmware | The normal firmware does not contain them |

Messages never contain Wi-Fi credentials, API keys or hardware identifiers. A connection
over Wi-Fi is not planned: it would need authentication.

If the connection is lost, the window keeps the last image and marks it as disconnected.

## Graphic test mode

**Approved on 2026-12-24**, to be developed after Hardware Live works.

It answers a need the other modes do not cover: seeing the screens drawn by the real board,
with its real sensors, memory and settings, as many times as needed and without wearing the
panel. For layout work alone, Standalone is enough and does not need the board.

| | Standalone | Hardware Live | Graphic test |
|---|---|---|---|
| Drawn by | Computer | Board | Board |
| Data | Scenarios | Real | Real |
| Navigation | Immediate | Follows the panel limits | Limited only by the connection |
| Physical panel | None | Updated | **Not updated** |

Rules:

1. The firmware draws into a separate memory area and does not send it to the panel. The
   panel is not even initialized for these images.
2. It must be enabled explicitly, and the window always shows
   `VIRTUAL ONLY - physical display not updated`.
3. It ends by itself if the connection is lost, after 15 minutes without commands, or when
   the board restarts.
4. Virtual images do not change the refresh counters.
5. The 24-hour maintenance refresh of the panel remains active.
6. When it ends there is no immediate refresh. The panel is updated by the next normal
   decision of `DisplayScheduler`.

**Technical point to solve.** The renderer draws on the global object `display`, and in
GxEPD2 1.6.8 its image buffer is private. The board therefore cannot simply read it or
redirect it. The new ClimaInk renderer should receive the drawing surface as a parameter:
the same code could then draw on the panel, in memory or in the simulator. The separate area
needs 48,000 bytes, available in PSRAM. The same solution is needed to send the image in
Hardware Live.

## SDL and platforms

**SDL3**, version 3.4 or later.

| Point | Finding |
|---|---|
| Platforms | Linux, Windows and macOS are [supported](https://github.com/libsdl-org/SDL/blob/release-3.4.x/docs/README-platforms.md) |
| License | [zlib](https://github.com/libsdl-org/SDL/blob/release-3.4.x/LICENSE.txt), compatible with GPL-3.0 |
| SDL2 | In [maintenance](https://wiki.libsdl.org/SourceCode), according to the SDL project: not a good start for new code |
| Included functions | Window, keyboard, mouse, whole-multiple scaling, simple text for the controls, PNG |
| Fedora 44 | `SDL3` and `SDL3-devel` 3.4.22, installed on the workstation |

No other graphical library is needed.

SDL covers the window, **not the rest of the program**. The current simulator has been
tested only on Linux:

| Part | Linux | macOS | Windows |
|---|---|---|---|
| Build with `make`, links and `g++` | Works | To be tried, the compiler is Clang | Needs MSYS2 or a different build |
| Time zone rules through `TZ`, `setenv` | Works | To be tried | Problem expected: these rules and `setenv` are not standard there |
| `libpng` | Works | To be installed | To be installed |
| Serial port, for Hardware Live | To be written | To be written | To be written |

- Two programs share the same code: `climaink-sim`, without SDL, for tests and CI, and
  `climaink-live`, with the window. The tests in CI do not need SDL.

*Proposals to preserve compatibility:*

- System-specific code only in the serial port and in one small platform file.
- CMake for both, if `make` is a problem on Windows. To be decided with a build test, not
  in advance.
- CI builds `climaink-live` on the three systems and starts it without a screen, with the
  SDL `dummy` driver. A platform is declared supported only after this passes.

## Development steps

*Proposal*, each step to be authorized. Steps 1 to 3 do not need the board and do not change
the firmware.

1. Done: window on Linux with Classic, zoom, full screen, PNG, virtual refresh.
2. Done: navigation, with the Dashboard and three placeholders. The other screens replace
   them one at a time in `simulator/src/screens.cpp`.
3. Build and start on Windows and macOS in CI.
4. Hardware Live, after M1 and together with `DisplayScheduler`, in M2.
5. Graphic test mode.

Tested automatically: cyclic navigation, counters separate from the navigation, PNG equal
to the approved image at 1x, 2x and in full screen.

Tests to write with Hardware Live:

- a sequence of fast requests produces only one refresh, for the last screen;
- graphic test mode sends nothing to the simulated controller.

## Decisions confirmed on 2026-12-24

1. SDL3, with `SDL3-devel` installed on the workstation.
2. Hardware Live shows the framebuffer really generated by the ESP32.
3. At least 180 s between physical refreshes requested from the window. Provisional, subject
   to the panel specifications.
4. Graphic test mode, virtual display only.
5. Zoom 1x, 2x, 3x and fit to window, without smoothing.
