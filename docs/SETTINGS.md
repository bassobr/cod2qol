# Settings

Every setting is on a page of *Options* > *Modern Options* in the game. They are stored in `cod2qol/cod2qol.cfg` next
to the game (one `set name "value"` line each; delete the file to return to the defaults) and can also be changed in
the console (`~`). The mod's own `qol_*` settings are not written to the game's config; the pad button bindings
(AUX1-AUX16) are ordinary key bindings of your player profile.

## Display

| Setting | Default | Values | What it does |
|---|---|---|---|
| `cg_fov` | 80 | 65-120 | Field of view for 4:3; wider screens get more on the sides (Hor+). |
| `qol_autoAspect` | 1 | 0/1 | Use the screen's real aspect ratio (Hor+ field of view, square pixels). |
| `qol_borderless` | 1 | 0/1 | Resolutions other than the display's own mode run as a borderless window. |
| `qol_customMode` | off | off, `WxH` | One extra resolution for the game's list (the menu offers common 21:9 / 32:9 / 4K sizes). |
| `qol_maxfps` | -1 | -1, 0, 30-1000 | Frame limit: -1 the display's refresh rate, 0 unlimited. |
| `qol_fpsLimiter` | 1 | 0/1 | The mod's precise limiter instead of the engine's millisecond sleep. |
| `r_swapInterval` | game | 0/1 | VSync (the game's own setting, shown here for convenience). |

## Graphics

| Setting | Default | Values | What it does |
|---|---|---|---|
| `qol_gfxOverride` | 0 | 0/1 | Override graphics quality with a preset. Off: the game's graphics menu applies unchanged. |
| `qol_gfxPreset` | 0 | 0-2 | 0 Original: every option of the game's graphics menu at its maximum, plus glow and heat distortion. 1 High: 16x anisotropy, supersampled alpha (foliage, fences), 16 dynamic lights, full model detail up to a longer distance. 2 Maximum: High plus 8x MSAA, 32 dynamic lights, full model detail at any distance. |

With a preset active, the options it controls are greyed out in the game's graphics menu and its texture settings.
The game keeps writing your own values to its config, so switching the override off (or uninstalling) returns exactly
to them; changes made in the game's menu while a preset is active are remembered as your values. *Apply* restarts the
renderer.

## Audio

| Setting | Default | Values | What it does |
|---|---|---|---|
| `qol_eax` | 1 | 0/1 | EAX 3 environmental audio (the game's "Creative Labs EAX 3" provider). |
| `qol_dsoal` | 1 | 0/1 | DirectSound through DSOAL + OpenAL Soft (needed for EAX without EAX hardware). |
| `qol_hrtf` | 0 | 0/1 | Headphone surround (OpenAL Soft HRTF). |

`qol_soundProvider` (read-only) shows the sound provider in use. *Apply* restarts the sound system.

## Controller

| Setting | Default | Values | What it does |
|---|---|---|---|
| `qol_pad` | 1 | 0/1 | Gamepad support (SDL3). |
| `qol_padSens` | 1.0 | 0.2-3.0 | Look sensitivity of the right stick. |
| `qol_padAdsSens` | 0.6 | 0.2-1.0 | Look sensitivity while aiming down the sights (blended with the aiming animation). |
| `qol_padInvert` | 0 | 0/1 | Invert the vertical look axis. |
| `qol_padDeadzone` | 0.15 | 0.0-0.5 | Stick dead zone. |
| `qol_padSticks` | 0 | 0-3 | Stick layout of the Xbox 360 version: Default, Southpaw, Legacy, Legacy Southpaw. |
| `qol_padButtons` | 0 | 0-1 | Button layout: Default (the Xbox 360 default), Finest Hour. Choosing one rebinds the pad buttons. |
| `qol_padHoldAds` | 1 | 0/1 | LT: hold to aim (1) or toggle (0). |
| `qol_padAssist` | 0 | 0-2 | Controller assist: Off, Light, Strong (see below). |
| `qol_padRumble` | 1 | 0/1 | Rumble when firing. |
| `qol_padGyro` | 0 | 0-2 | Gyro aiming: off, always, only while aiming down the sights. |
| `qol_padGyroSens` | 1.0 | 0.2-4.0 | Gyro sensitivity. |
| `qol_padGlyphs` | 0 | 0-4 | Button labels in hints: automatic, Xbox, PlayStation, Nintendo, Steam Deck. |

The pad buttons are the keys AUX1-AUX16 and can be bound in the game's controls menu like any key (*Restore default
bindings* on the Controller page applies the chosen button layout).

**Controller assist** works only while the gamepad is the last device used:

| | Light | Strong |
|---|---|---|
| Enemy accuracy against you | -15 % | -30 % |
| Your health | +20 % | +40 % |
| Grace period before death | +1 s | +2 s |
| Weapon kick (camera) | about -30 % | about -50 % |
| Aim slowdown near a visible enemy | 30 % | 50 % |
| Aim snap on LT (cone) | 7 degrees | 11 degrees |

## Misc

| Setting | Default | Values | What it does |
|---|---|---|---|
| `qol_skipIntro` | 1 | 0/1 | Skip the intro videos. |
| `cg_drawFPS` | game | 0/1 | The game's FPS counter. |
| `qol_debug` | 0 | 0/1 | More detail in `cod2qol/cod2qol.log`. |

`qol_version` (read-only) shows the mod's version.

## Console commands

| Command | What it does |
|---|---|
| `qol_status` | Version, game build, language. |
| `qol_display` | Resolution, aspect ratio, field of view, window mode. |
| `qol_fpsstats [reset]` | Frame-time statistics since the last reset (average, 1 % low, CPU load). |
| `qol_gfx` | Graphics override state, the preset's values and your own. |
| `qol_padstatus` | The active gamepad, stick and trigger values. |
| `qol_padassist` | Controller assist state and the nearest visible enemy. |
| `qol_paddefaults` | Bind the pad buttons to the chosen button layout. |
| `qol_menustatus` | The open menus and the focused item (for menu work). |
| `qol_kickstat` | The largest camera kick since the last call (for tuning). |

Development and test commands (used by `assets/autotest/`): `qol_openmenu`, `qol_closemenu`, `qol_padsim_connect`,
`qol_padsim_button`, `qol_padsim_axis` (a virtual gamepad), `qol_mousesim`, `qol_lang` (preview the mod's texts in
another language, -1 = the game's language).
