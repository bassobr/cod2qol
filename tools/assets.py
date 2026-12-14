#!/usr/bin/env python3
"""Asset pipeline for cod2qol.

  tools/assets.py build
      Generates our option pages (the qol_options menuDef) from PAGES below,
      compiles assets/strings/*.json into src/core/loc_strings.gen.h (the DLL
      answers @COD2QOL_* lookups itself - shipping localized_<lang>_*.iwd files
      would change the game's language detection) and writes the mod's menu and
      its pieces of the run-time menu patches to src/ui/menu_patch.gen.h.

The game's own menu files are never part of this repository or the package:
the DLL patches them while the game loads them (src/ui/menu_patch_text.cpp).
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "assets"

# Every language the engine knows, in loc_language index order (table at
# 0x5A4BA0 in the exe) -> codepage of that edition's fonts.
LANGUAGES = {
    "english": "cp1252", "french": "cp1252", "german": "cp1252", "italian": "cp1252",
    "spanish": "cp1252", "british": "cp1252", "russian": "cp1251", "polish": "cp1250",
    "korean": "cp949", "taiwanese": "cp950", "japanese": "cp932", "chinese": "cp936",
    "thai": "cp874", "leet": "cp1252", "czech": "cp1250",
}

# ---------------------------------------------------------------------------
# Our option pages. Each row: (kind, label key, dvar, extra)
#   yesno  - boolean dvar
#   slider - float dvar, extra = (default, min, max)
#   multi  - string dvar with a list of choices, extra = [(label, value), ...]
#   multif - numeric dvar with a list of choices, extra = [(label, number), ...]
#   text   - read-only dvar value
#   info   - a line of text spanning the page
#   button - label (raw "@REF" allowed), extra = menu script action
#   gap    - empty row
# ---------------------------------------------------------------------------
# All pages live in ONE menuDef ("qol_options"): the main-menu UI context may
# hold at most 64 menuDefs, the game already uses 54 and loads ~7 more when a
# level starts. Pages are switched with the dvar ui_qol_page.
MENU_NAME = "qol_options"
PAGE_DVAR = "ui_qol_page"
PAGES = {
    "display": ("DISPLAY", [
        ("slider", "FOV", "cg_fov", (80, 65, 120)),
        ("yesno", "NATIVE_ASPECT", "qol_autoAspect", None),
        ("yesno", "BORDERLESS", "qol_borderless", None),
        ("multi", "EXTRA_RES", "qol_customMode", [
            ("@COD2QOL_OFF", "off"), ("2560x1080", "2560x1080"), ("3440x1440", "3440x1440"),
            ("3840x1080", "3840x1080"), ("3840x1600", "3840x1600"), ("3840x2160", "3840x2160"),
            ("5120x1440", "5120x1440"), ("5120x2160", "5120x2160")]),
        ("multif", "FPS_LIMIT", "qol_maxfps", [
            ("@COD2QOL_FPS_AUTO", -1), ("30", 30), ("45", 45), ("60", 60), ("90", 90), ("120", 120),
            ("144", 144), ("165", 165), ("240", 240), ("@COD2QOL_FPS_UNLIMITED", 0)]),
        ("yesno", "PRECISE_LIMITER", "qol_fpsLimiter", None),
        ("yesno", "VSYNC", "r_swapInterval", None),
        ("gap", None, None, None),
        ("info", "DISPLAY_HINT", None, None),
        ("button", "@MENU_APPLY", None, 'exec "vid_restart"'),
    ]),
    "audio": ("AUDIO", [
        ("yesno", "EAX", "qol_eax", None),
        ("text", "SOUND_PROVIDER", "qol_soundProvider", None),
        ("yesno", "DSOAL", "qol_dsoal", None),
        ("yesno", "HRTF", "qol_hrtf", None),
        ("gap", None, None, None),
        ("info", "AUDIO_HINT", None, None),
        ("info", "AUDIO_HINT2", None, None),
        ("button", "@MENU_APPLY", None, 'exec "snd_restart"'),
    ]),
    "controller": ("CONTROLLER", [
        ("yesno", "PAD_ENABLE", "qol_pad", None),
        ("text", "PAD_ACTIVE", "qol_padName", None),
        ("slider", "PAD_SENS", "qol_padSens", (1.0, 0.2, 3.0)),
        ("slider", "PAD_ADS_SENS", "qol_padAdsSens", (0.6, 0.2, 1.0)),
        ("yesno", "PAD_INVERT", "qol_padInvert", None),
        ("slider", "PAD_DEADZONE", "qol_padDeadzone", (0.15, 0.0, 0.5)),
        ("multif", "@MENU_THUMBSTICK_LAYOUT", "qol_padSticks", [("@MENU_DEFAULT", 0), ("@MENU_SOUTHPAW", 1),
                                                               ("@MENU_LEGACY", 2), ("@MENU_LEGACY_SOUTHPAW", 3)]),
        ("multif", "@MENU_BUTTON_LAYOUT", "qol_padButtons", [("@MENU_DEFAULT", 0), ("@MENU_FINEST_HOUR", 1)]),
        ("yesno", "PAD_HOLD_ADS", "qol_padHoldAds", None),
        ("multif", "PAD_ASSIST", "qol_padAssist", [("@COD2QOL_OFF", 0), ("@COD2QOL_ASSIST_LIGHT", 1),
                                                    ("@COD2QOL_ASSIST_STRONG", 2)]),
        ("yesno", "PAD_RUMBLE", "qol_padRumble", None),
        ("multif", "PAD_GYRO", "qol_padGyro", [("@COD2QOL_OFF", 0), ("@COD2QOL_GYRO_ALWAYS", 1), ("@COD2QOL_GYRO_ADS", 2)]),
        ("slider", "PAD_GYRO_SENS", "qol_padGyroSens", (1.0, 0.2, 4.0)),
        ("multif", "PAD_GLYPHS", "qol_padGlyphs", [("@COD2QOL_GLYPH_AUTO", 0), ("Xbox", 1), ("PlayStation", 2),
                                                    ("Nintendo", 3), ("Steam Deck", 4)]),
        ("gap", None, None, None),
        ("button", "PAD_DEFAULTS", None, 'exec "qol_paddefaults"'),
    ]),
    "graphics": ("GRAPHICS", [
        ("yesno", "GFX_OVERRIDE", "qol_gfxOverride", None),
        ("multif", "GFX_PRESET", "qol_gfxPreset", [("@COD2QOL_GFX_ORIGINAL", 0), ("@COD2QOL_GFX_HIGH", 1),
                                                   ("@COD2QOL_GFX_MAXIMUM", 2)]),
        ("info", "GFX_HINT", None, None),
        ("info", "GFX_HINT2", None, None),
        ("info", "GFX_HINT3", None, None),
        ("gap", None, None, None),
        ("button", "@MENU_APPLY", None, 'exec "vid_restart"'),
    ]),
    "misc": ("MISC", [
        ("yesno", "SKIP_INTRO", "qol_skipIntro", None),
        ("yesno", "SHOW_FPS", "cg_drawFPS", None),
        ("yesno", "DEBUG_LOG", "qol_debug", None),
        ("text", "VERSION", "qol_version", None),
    ]),
}
PAGE_ORDER = ["display", "graphics", "audio", "controller", "misc"]

# Every sub page the options menu may have open (original + ours).
ORIGINAL_SUBPAGES = [
    "options_look", "options_move", "options_shoot", "options_misc", "options_graphics",
    "options_sound", "options_game", "options_view", "options_defaults", "options_driverinfo",
    "options_credits", "options_multi", "options_graphics_defaults", "options_graphics_texture",
    "options_control_defaults",
]

ROW_STEP = 15


def ref(key):
    # "@MENU_..." etc.: the game's own localized string, otherwise one of ours
    return key if key.startswith("@") else f"@COD2QOL_{key}"


# --------------------------------------------------------------------- pages
def show_on(page):
    return f'dvartest "{PAGE_DVAR}"\n\t\tshowDvar {{ "{page}" }}'


def label_item(key, y, page):
    return f"""
	itemDef
	{{
		name other
		{show_on(page)}
		type ITEM_TYPE_BUTTON
		text "{ref(key)}"
		rect 0 {y} 1 13
		origin OPTIONS_ITEM_ORIGIN
		textstyle	OPTIONS_ITEM_TEXT_STYLE
		textalign	OPTIONS_ITEM_ALIGN
		textalignx	0
		textaligny	OPTIONS_ITEM_ALIGN_Y
		textscale	OPTIONS_CONTROL_TXTSCALE
		style		WINDOW_STYLE_FILLED
		backcolor	OPTIONS_CONTROL_BACKCOLOR
		forecolor	OPTIONS_CONTROL_FORECOLOR
		visible 1
		decoration
	}}"""


def control_item(kind, dvar, y, page, extra=None):
    click = 'action { play "mouse_click"; }\n\t\tmouseEnter { play "mouse_over"; }'
    if kind == "yesno":
        body = f'type ITEM_TYPE_YESNO\n\t\ttext " "\n\t\tdvar "{dvar}"\n\t\t{click}'
    elif kind == "slider":
        d, lo, hi = extra
        body = f'type ITEM_TYPE_SLIDER\n\t\ttext " "\n\t\tdvarfloat "{dvar}" {d} {lo} {hi}\n\t\tmouseEnter {{ play "mouse_over"; }}'
    elif kind == "multif":
        choices = " ".join(f'"{lbl}" {val}' for lbl, val in extra)
        body = f'type ITEM_TYPE_MULTI\n\t\ttext " "\n\t\tdvar "{dvar}"\n\t\tdvarFloatList {{ {choices} }}\n\t\t{click}'
    elif kind == "multi":
        choices = ", ".join(f'"{lbl}", "{val}"' for lbl, val in extra)
        body = f'type ITEM_TYPE_MULTI\n\t\ttext " "\n\t\tdvar "{dvar}"\n\t\tdvarStrList {{ {choices} }}\n\t\t{click}'
    else:  # text
        body = f'type ITEM_TYPE_TEXT\n\t\tdvar "{dvar}"\n\t\tdecoration'
    if kind == "slider":
        # sliders draw their bar left of the text position: shift like the stock menus
        pass
    return f"""
	itemDef
	{{
		name other
		{show_on(page)}
		{body}
		rect -30 {y} OPTIONS_BIND_SIZE
		origin OPTIONS_ITEM_ORIGIN
		textstyle	OPTIONS_ITEM_TEXT_STYLE
		textalign	OPTIONS_ITEM_ALIGN
		textalignx	OPTIONS_BIND_ALIGN_X
		textaligny	OPTIONS_ITEM_ALIGN_Y
		textscale	OPTIONS_CONTROL_TXTSCALE
		style		WINDOW_STYLE_FILLED
		backcolor	OPTIONS_CONTROL_BACKCOLOR
		forecolor	OPTIONS_CONTROL_FORECOLOR
		visible 1
	}}"""


def info_item(key, y, page):
    return f"""
	itemDef
	{{
		name other
		{show_on(page)}
		type ITEM_TYPE_TEXT
		text "{ref(key)}"
		rect 0 {y} 300 13
		origin OPTIONS_ITEM_ORIGIN
		textstyle	OPTIONS_ITEM_TEXT_STYLE
		textalign	OPTIONS_ITEM_ALIGN
		textaligny	OPTIONS_ITEM_ALIGN_Y
		textscale	OPTIONS_CONTROL_TXTSCALE
		forecolor	.7 .7 .7 1
		visible 1
		decoration
	}}"""


def button_item(label, action, y, page):
    text = label if label.startswith("@") else ref(label)
    return f"""
	itemDef
	{{
		name other
		{show_on(page)}
		type ITEM_TYPE_BUTTON
		text "{text}"
		rect 0 {y} 120 13
		origin OPTIONS_ITEM_ORIGIN
		textstyle	OPTIONS_ITEM_TEXT_STYLE
		textalign	OPTIONS_ITEM_ALIGN
		textaligny	OPTIONS_ITEM_ALIGN_Y
		textscale	OPTIONS_CONTROL_TXTSCALE
		forecolor	OPTIONS_CONTROL_FORECOLOR
		visible 1
		mouseEnter {{ play "mouse_over"; }}
		action {{ play "mouse_click"; {action}; }}
	}}"""


def header_item(title, page):
    return f"""
	itemDef
	{{
		type			ITEM_TYPE_TEXT
		{show_on(page)}
		origin			HEADER_ORIGIN
		forecolor		1 1 1 1
		text			"{ref(title)}"
		textfont		UI_FONT_NORMAL
		textscale		HEADER_SIZE
		visible			1
		decoration
	}}"""


def gen_menu():
    items = []
    for page in PAGE_ORDER:
        title, rows = PAGES[page]
        items.append(header_item(title, page))
        for i, (kind, key, dvar, extra) in enumerate(rows):
            y = i * ROW_STEP
            if kind == "gap":
                continue
            if kind == "info":
                items.append(info_item(key, y, page))
            elif kind == "button":
                items.append(button_item(key, extra, y, page))
            else:
                items.append(label_item(key, y, page))
                items.append(control_item(kind, dvar, y, page, extra))
    return f"""// GENERATED by tools/assets.py - do not edit
#include "ui/menudef.h"
{{
menuDef
{{
	name {MENU_NAME}
	fullScreen 0
	rect OPTIONS_WINDOW_POS OPTIONS_WINDOW_SIZE
	focusColor GLOBAL_FOCUSED_COLOR
	soundloop ""
	onOpen {{ setdvar ui_background_gradient_show "1"; }}
	onESC {{ close options_menu; }}
{''.join(items)}
}}
}}
"""


# ------------------------------------------------------------------- strings
def c_bytes(b: bytes) -> str:
    out = []
    for ch in b:
        if 32 <= ch < 127 and chr(ch) not in '\\"?':
            out.append(chr(ch))
        else:
            out.append("\\%03o" % ch)  # octal: never swallows following hex digits
    return '"' + "".join(out) + '"'


def gen_loc_header(sources) -> str:
    rows = []
    for src in sources:
        data = json.loads(src.read_text(encoding="utf-8"))
        prefix = src.stem.upper()
        for key, tr in data.items():
            if key.startswith("_"):
                continue
            texts = []
            for lang, cp in LANGUAGES.items():
                text = tr.get(lang) or (tr.get("english") if lang != "british" else None) or tr["english"]
                texts.append(c_bytes(text.encode(cp)))
            rows.append(f'    {{"{prefix}_{key}", {{{", ".join(texts)}}}}},')
    langs = ", ".join(LANGUAGES)
    return f"""// GENERATED by tools/assets.py from assets/strings/*.json - do not edit.
// Text per loc_language index: {langs}
// Each string is encoded in the codepage of that language's game edition.
#pragma once
namespace qol::loc_data {{
constexpr int kLanguageCount = {len(LANGUAGES)};
struct Entry {{
    const char* key;
    const char* text[kLanguageCount];
}};
inline const Entry kEntries[] = {{
{chr(10).join(rows)}
}};
}} // namespace qol::loc_data
"""


# ------------------------------- the mod's pieces of the run-time menu patches
def our_closes(indent):
    return f"{indent}close {MENU_NAME};\n"


def section_items():
    def item(text, y, scale, page=None):
        action = ""
        if page:
            closes = "".join(f"\t\t\t\tclose {p};\n" for p in ORIGINAL_SUBPAGES)
            action = f"""
			mouseEnter
			{{
				play "mouse_over";
			}}
			action
			{{
				play "mouse_click";
{closes}				setdvar {PAGE_DVAR} "{page}";
				open {MENU_NAME};
			}}"""
        else:
            action = "\n\t\t\tdecoration"
        x = 385 if page is None else 400
        return f"""
		itemDef
		{{
			name qol_section
			text "{text}"
			type ITEM_TYPE_BUTTON
			style WINDOW_STYLE_EMPTY
			textstyle TEXT_ON_BG_STYLE
			rect {x} {y} 130 13
			textalign 0
			textscale {scale}
			textalignx 0
			textaligny 12
			forecolor .9 .9 .9 1
			visible 1
			textfont UI_FONT_NORMAL{action}
		}}
"""
    parts = ["\n\t\t// --- cod2qol: Modern Options section ---", item(ref("SECTION"), 300, ".35")]
    for i, page in enumerate(PAGE_ORDER):
        parts.append(item(ref(PAGES[page][0]), 314 + i * 13, ".3", page))
    return "".join(parts)


# ------------------------------------------------- graphics menu lock (1.3.1)
# While a graphics preset of the mod is active, the options it controls are shown
# disabled (greyed) in the game's graphics menu. The DLL keeps these dvars up to date:
#   ui_qol_gfxlock  "1" preset active, else "0"
#   ui_qol_gfx_tex  "on" / "off" (manual texture settings) or "locked"
#   ui_qol_gfx_dl   "on" / "dx7" (DirectX 7: no dynamic lights) or "locked"
# (menu half, dvar or label text) -> (lock dvar, values meaning "normal", values meaning "hidden",
# extra entries for the greyed copy's value list). Half 1 = graphics page, 2 = texture popup.
# (lock dvar, value showing the normal copy, value showing the greyed copy). The engine only
# evaluates single-value lists reliably, so the greyed copy uses showDvar + disableDvar with
# the same value: whenever it is visible it is also disabled.
LOCK = ("ui_qol_gfxlock", '"0"', '"1"')
TEX = ("ui_qol_gfx_tex", '"on"', '"locked"')
DL = ("ui_qol_gfx_dl", '"on"', '"locked"')
GFX_LOCKED_ITEMS = {
    (1, "ui_r_texturemode"): (LOCK, ""), (1, "@MENU_TEXTURE_FILTER"): (LOCK, ""),
    (1, "ui_r_aasamples"): (LOCK, '"8x" 8'), (1, "@MENU_ANTIALIASING"): (LOCK, ""),
    (1, "r_dlightlimit"): (DL, '"16" 16 "32" 32'), (1, "@MENU_NUMBER_OF_DYNAMIC_LIGHTS"): (DL, ""),
    (1, "ui_lod"): (LOCK, ""), (1, "@MENU_MODEL_DETAIL"): (LOCK, ""),
    (1, "ui_zfeather"): (LOCK, ""), (1, "@MENU_ZFEATHER_SMOKE"): (LOCK, ""),
    (1, "ai_corpsecount"): (LOCK, ""), (1, "@MENU_NUMBER_OF_CORPSES"): (LOCK, ""),
    (2, "ui_r_picmip_manual"): (LOCK, ""), (2, "@MENU_TEXTURE_QUALITY"): (LOCK, ""),
    (2, "ui_r_picmip"): (TEX, ""), (2, "@MENU_TEXTURE_RESOLUTION"): (TEX, ""),
    (2, "ui_r_picmip_bump"): (TEX, ""), (2, "@MENU_NORMAL_MAP_RESOLUTION"): (TEX, ""),
    (2, "ui_r_picmip_spec"): (TEX, ""), (2, "@MENU_SPECULAR_MAP_RESOLUTION"): (TEX, ""),
}


# ---------------------------------------------- menu patches applied at run time
# The game's own menu files are never shipped: the DLL patches ui/options.menu,
# ui/options_graphics.menu and ui/menus.txt while the game loads them from the
# player's installation (src/ui/menu_patch.cpp). This header carries only the
# mod's own pieces.
MENU_PATCH_HEADER = ROOT / "src" / "ui" / "menu_patch.gen.h"


def c_raw(name, text):
    return f'constexpr const char* {name} = R"qol({text})qol";\n'


def gen_menu_patch_header() -> str:
    out = ["// generated by tools/assets.py - do not edit\n#pragma once\n\nnamespace qol::menu_patch::gen {\n"]
    out.append(c_raw("kMenuName", MENU_NAME))
    out.append(c_raw("kSectionItems", section_items().lstrip("\n") + "\n"))
    menu = gen_menu()
    body = menu[menu.index("{") + 1:menu.rindex("}")]  # the menuDef without the file's outer braces
    out.append(c_raw("kOwnMenu", "\n\t// --- cod2qol: the Modern Options pages ---" + body.replace("\r\n", "\n")))
    out.append("struct Lock { int half; const char* key; const char* test; const char* normal; const char* locked;"
               " const char* extra; };\n")
    out.append("constexpr Lock kLocks[] = {\n")
    for (half, key), ((test, normal, locked), extra) in GFX_LOCKED_ITEMS.items():
        q = lambda s: '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
        out.append(f"    {{{half}, {q(key)}, {q(test)}, {q(normal)}, {q(locked)}, {q(extra)}}},\n")
    out.append("};\n} // namespace qol::menu_patch::gen\n")
    return "".join(out)


# --------------------------------------------------------------------- build
def build():
    header = gen_menu_patch_header()
    if not MENU_PATCH_HEADER.exists() or MENU_PATCH_HEADER.read_text() != header:
        MENU_PATCH_HEADER.write_text(header)
        print(f"{MENU_PATCH_HEADER.relative_to(ROOT)} regenerated")
    text = gen_loc_header(sorted((ASSETS / "strings").glob("*.json")))
    loc = ROOT / "src" / "core" / "loc_strings.gen.h"
    if not loc.exists() or loc.read_text() != text:
        loc.write_text(text)
        print(f"{loc.relative_to(ROOT)} regenerated")


if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] == "build":
        build()
    else:
        print(__doc__)
        sys.exit(1)
