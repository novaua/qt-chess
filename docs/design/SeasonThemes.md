# Season themes: Christmas and Icy

How to give Chess++ the two looks that the website **Viger Chess** already has, so that a joint Christmas release looks like one thing: the same board colours, the same surfaces and accent, the same ribbon and snow.

- **For:** a developer, or Claude Code, working in `qt-chess`. Nothing else is needed.
- **Status:** agreed by the owner in outline, 2026-12-25 (Automatic is the default, T5). Nothing is built in Chess++ yet. On the website both looks are live, and all colours below are copied from its style sheet.
- **Chess++ read at:** `develop`, commit `c7a32142` (25.12.26). File and line numbers are at that commit.
- **Extends** [ThemeTokens.md](ThemeTokens.md), whose rule stays: no QML file outside `Theme.qml` hard-codes a colour.

## 1. In short

| Step | What | Size |
|---|---|---|
| **T1** | A "look" beside light and dark: Classic, Icy, Christmas. Colours in `Theme.qml`, one new row in Settings | medium |
| **T2** | The accent of the Fluent controls (buttons, switches) follows the look | small, with one trap |
| **T3** | Christmas only: a ribbon along the top edge | very small |
| **T4** | Christmas only: snow behind the page | small to medium |
| **T5** | Christmas by itself in the season | small |

T1 and T2 belong together. For the Christmas release add T5, or nobody sees Christmas without looking for it. T3 and T4 can follow.

**Four rules**

1. **Classic is Chess++ exactly as it is today**, every pixel. Existing screenshots must not change.
2. **Light and dark stay a separate choice.** Each look has both.
3. **High contrast wins** over every look: system colours, no ribbon, no snow. The board then goes back to the Classic colours.
4. **Reduce animations** means no snow at all, not still snow.

**The time.** Christmas shows from 1 December to 14 January, here and on the website. A release after 14 January should have Icy ready as the winter look.

## 2. How it looks on the website

| Christmas, light | Christmas, dark |
|---|---|
| ![Board, Christmas, light](season-themes/christmas-light-board.jpg) | ![Board, Christmas, dark](season-themes/christmas-dark-board.jpg) |

| Icy, light | Icy, dark |
|---|---|
| ![Board, Icy, light](season-themes/icy-light-board.jpg) | ![Board, Icy, dark](season-themes/icy-dark-board.jpg) |

Buttons and cards, Christmas, dark:

![Quick pairing, Christmas, dark](season-themes/christmas-dark-home.jpg)

What makes the likeness: the board, the accent and the tinted surfaces. **Not to copy:** the site's fonts and its navigation column. Chess++ keeps Segoe UI, its command bar and its layout. The pieces in the pictures are the Chessnut set, which Chess++ has too. The look does not change the player's piece set.

## 3. The colours

### Surfaces and text

| Token | Icy light | Icy dark | Christmas light | Christmas dark |
|---|---|---|---|---|
| `windowBg` | `#EAF4FA` | `#0B1721` | `#F3F7F1` | `#0C1B13` |
| `layerBg` | `#DBEBF5` | `#0F1E2A` | `#E1EDE0` | `#102317` |
| `cardBg` | `#FAFDFF` | `#13232F` | `#FFFFFF` | `#14281D` |
| `cardBgHover` | `#EEF6FA` | `#172B39` | `#F4F7F5` | `#1F2F1F` |
| `cardStroke`, `divider` | `#C5DBE7` | `#223A4B` | `#D0DECE` | `#264232` |
| `textPrimary` | `#0F2433` | `#E3F0F7` | `#18241B` | `#F2EEE1` |
| `textSecondary` | `#3F5A6B` | `#9FB7C5` | `#48584B` | `#B0C0B1` |
| `textDisabled` | `#6D8696` | `#678092` | `#75867A` | `#728775` |
| `accent` | `#0B6799` | `#6CC3EE` | `#1B6440` | `#EFBB4C` |

- `layerBg` is the site's navigation column. In Chess++ it colours the command bar and the side panel.
- **The Christmas accent is green or gold, never red.** Red already means "resign" and "delete".
- **Unchanged in every look:** `success`, `caution`, `critical` and their backgrounds, `inaccuracy`, `mistake`, `playerTitle`, `botTitle`, `scrim`, `homeBackdropOpacity`. `selectedBg` and `focusStroke` follow by themselves.

Contrast, computed from these values: main text 13:1 or more on all three surfaces, secondary text 6:1 or more, accent as text 5:1 or more, the status colours on cards 5:1 or more, the button's own text on the accent 6:1 or more.

### The board (the same in light and dark)

| Token | Classic (today) | Icy | Christmas |
|---|---|---|---|
| `squareLight` | `#ECF0F1` | `#E6F1F7` | `#F4ECD8` |
| `squareDark` | `#2F4F4F` | `#7EA8C3` | `#5C9270` |
| `lastMove` | `#A8D8EA` at 70 % | `#F5CD50` at 55 % | `#ECB832` at 55 % |
| `selected` | accent at 45 % | `#0F4682` at 45 % | `#B2222D` at 50 % |
| `legalMoveDot` | black at 22 % | `#0F4682` at 45 % | `#B2222D` at 50 % |
| `premove` | `#C42B1C` at 50 % | `#5A3296` at 40 % | `#141E55` at 45 % |
| `premoveDot` | `#8B1A10` at 40 % | `#5A3296` at 40 % | `#141E55` at 45 % |
| `dropSquare` | accent | `#0F4682` | `#B2222D` |
| `bestMoveArrow` | `#2E9E41` | `#1E3A8A` | `#1E3A8A` |

All but the last two rows are the site's own colours. The reasons behind them, so that nobody "tidies" them:

- **Last move is warm in Icy too.** A blue one is lost on the blue squares.
- **Premove cannot be red at Christmas**, because the selected square and the dots are.
- **The best-move arrow cannot stay green** (the site has no such arrow, so this is our proposal). On the green Christmas squares today's `#2E9E41` has a contrast of 1.03, so it cannot be seen. Dark blue has 2.4 there and 3.1 on Icy.
- **The played move's arrow** (`markArrowColor`: red, orange, light blue) is weak too on the new dark squares, at 1.1 to 1.5. Give the arrows of `MoveArrows.qml` a thin dark outline in the two new looks, and check it by eye.
- **The first square of the last move** is drawn at a further 70 % (`ChessBoxes.qml:43`). On the site both squares are equal. Make that factor a token: 0.7 in Classic, 1 in the others.
- **The king in check** keeps its glow. On Christmas green the yellow middle does the work, and the red edge hardly shows. Check the `check` scene.

These places take the board's colours from `Theme` and follow by themselves: `ChessBoxes.qml`, `BoardPreview.qml` (the small boards), the coordinates in `ChessBoard.qml:215`, `PawnPromotionOptions.qml`, `PieceSetPicker.qml`, `NavigationLayer.qml`.

## 4. The steps

### T1. The look

1. `AppSettings.qml`: `property string look: "auto"`: `auto`, `classic`, `icy` or `christmas`. A name, not a number, as `pieceSet`. An unknown name counts as `auto`. **Until T5 is built, `auto` shows Classic.**
2. `Theme.qml`: `readonly property string look`: the look that shows, so never `auto`. It is `classic` while `highContrast` is on. One table with the values of section 3 for the two looks. Each role asks the table first and keeps today's expression for Classic. The order is always: high contrast, then the look, then today's light and dark.
3. `SettingsPage.qml`, Appearance card, right under "App theme": a row **"Look"** with Automatic (from T5 on), Classic, Icy, Christmas. It changes at once, as the theme does.
4. `ScreenshotScene.qml:25` sets the theme for stable pictures. Set `look` there too, to `classic`, and let `Take-Screenshot.ps1` ask for another one (`-Look christmas`).
5. Update `ThemeTokens.md`: section 3 says that the board's colours do not change.

**Done when:** each look can be chosen and survives a restart. All Classic screenshots are the same as before. With `-HighContrast`, a look changes nothing.

### T2. The accent

**The problem.** The Fluent controls take their colour from the window's `palette.accent`, not from `Theme.accent`. Today `ChessGame.qml:259` copies the palette's accent into `Theme.systemAccent`. If you now also set the palette from `Theme.accent`, the two feed each other.

**Do:** turn the direction around.

```qml
// Theme.qml: systemAccent goes. The system's accent comes from SystemPalette.
readonly property color accent: highContrast ? _sys.highlight
                              : _look ? _look.accent      // the table of section 3
                              : _sys.accent

// ChessGame.qml, instead of line 259
Binding { target: root.palette; property: "accent"; value: Theme.highContrast ? Theme.systemAccent : Theme.accent }
```

Here `Theme.systemAccent` is a read-only alias of `_sys.accent`. The tests or scenes that set `systemAccent` must change with it.

**As built (BL-67):** the binding sets `palette.active.accent` and `palette.inactive.accent`. `palette.accent`, as above, sets
the disabled group too, and disabled accent buttons ("Create profile" without a name) are then no longer grey.

**The trap.** Do not write the binding with `when:` and a restore mode. That was tried: after going back to Classic, a change between light and dark leaves the old scheme's accent in the controls. The binding above, always on, was right in every order tried.

This was checked with Qt 6.12 and FluentWinUI3 in a small test window, not in Chess++: Button, Switch, ComboBox, Dialog and Menu all follow the window's accent. The style writes white on the accent in light and black in dark, which fits all four accents.

**Done when:** "New game", the switches and the focused text fields are green (light) or gold (dark) at Christmas. Look, light and dark can be changed in any order, and Classic always comes back to the Windows accent.

### T3. The ribbon (Christmas only)

**Built (BL-69):** `Ribbon.qml`.

A strip along the top edge of the window's content, over the pages, 3 px high. It takes no room and no clicks. It repeats every 77 px:

| From | To | Colour |
|---|---|---|
| 0 | 32 | red: `#B2222D`, dark `#C5323C` |
| 32 | 38 | gold `#E3B341` |
| 38 | 70 | the accent |
| 70 | 77 | gold `#E3B341` |

On Christmas dark the accent is itself gold, so the strip shows red and gold there, as on the site.

**Done when:** it is there on every page at Christmas, and buttons under it can be clicked up to the edge.

### T4. Snow (Christmas only)

**Built (BL-69):** `Snow.qml`, `Theme.snowing`, `Theme.pageBg`.

**On the site:** 32 flakes, always **behind** cards, buttons and the board, never over them. With `size` drawn at random for each flake:

| | Value |
|---|---|
| Size | 3 to 8 px, round |
| Nearness | `near = (size - 3) / 5` |
| Opacity | `0.35 + 0.45 * near` |
| Time to fall | `26 - 10 * near` seconds, give or take 3 |
| Sideways | up to 60 px either way: out by the middle of the fall, back at the bottom |
| Start | at a random height, so that the snow is already falling when the page opens |
| Colour | `#A9C4B8`, dark `#DFE9E4` |

**Where it goes.** One item in `ChessGame.qml`, after the background photo (line 283) and before the `StackView`. But only Welcome, the profile picker and Home are see-through. Continue, Game, Games, Online, Profile and Settings paint their own `Theme.windowBg` over it. Give those pages a new token as background, `Theme.pageBg`: `"transparent"` when it snows, else `windowBg`. The window behind has the same colour, so nothing else changes. Look at the page transitions once with this, since two pages overlap for a moment.

**Cost.** Use plain `Rectangle` items with animators that run on the render thread, or `QtQuick.Particles` if the build has it already. **Stop it** when the window is minimised or hidden, in a screenshot scene, and with Reduce animations. A running engine needs the processor more than the snow does, so measure once in a game against the computer.

**Done when:** it snows around the board and never on it, nothing falls with Reduce animations on, and a minimised window uses no processor time for it.

### T5. Christmas by itself

**Built (BL-68).** Decided (the owner, 25.12.26): a fourth choice in "Look", **Automatic, and it is the default**: Christmas from 1 December to 14 January, both days included, by the computer's own date, and Classic otherwise. So everybody sees Christmas without opening Settings, and it goes away by itself. The app works offline, so this needs no server. Take the date at the start and when the day changes. Scenes and tests must be able to set it.

The website does the same with the same dates, by Polish time. This is written and goes live with the next version of the site. The site's owner can switch that off there and choose any look for all visitors.

If the app should follow whatever the website shows, `GET /x/theme` says it: see change U15 in [chesspp-update-251226.md](../rookrelay/chesspp-update-251226.md). That is optional.

**Done when:** on a fresh profile the look is Automatic. With it, 30 November is Classic, 1 December and 14 January are Christmas, 15 January is Classic. A look chosen by hand is never changed.

## 5. Still open

**"Look" as the word in Settings?** "Theme" is taken there by light and dark. Go ahead with "Look" unless the owner says otherwise.

## 6. Check it

1. The scenes `home`, `game`, `check`, `drag`, `select`, `settings`, `online`, `games`, `computer`, `result`, each in both looks, light and dark. Then all scenes in Classic against the old pictures.
2. An analysed game with a `??` and a best move, in both looks: both arrows are easy to see on dark squares.
3. A premove, with the opponent's last move showing: the two pairs of squares can be told apart.
4. Beside the website in the same look: board, buttons and page colour match.
5. High contrast and Reduce animations, each with Christmas on.
