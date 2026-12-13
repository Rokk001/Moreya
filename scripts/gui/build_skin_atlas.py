#!/usr/bin/env python3
"""Assemble the painted skin sources without changing their design-pixel sizes."""

import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET

from PIL import Image


ROOT = Path(__file__).resolve().parents[2]
import sys
# ODP_ASSETS_SRC (else <repo>/assets-src) holds the asset sources, see scripts/assets_src.py
sys.path.insert(0, str(ROOT / 'scripts'))
from assets_src import assets_src_dir  # noqa: E402
import content_packages  # noqa: E402

import os  # noqa: E402


# The skin and icon atlases live in the content packages (gui-skin, core-gui), not in the public gui folder.
def content_gui(package):
    """gui folder of a content package; MOREYA_CONTENT_DIR must name the packages folder."""
    base = os.environ.get("MOREYA_CONTENT_DIR")
    if not base:
        raise SystemExit("MOREYA_CONTENT_DIR must point to the content packages folder")
    return Path(base) / package / "gui"


SOURCES = assets_src_dir(ROOT) / "gui/skin"
# The skin follows the chosen in-game sheet: its source folder is cut from that sheet (tools/content-split/cs10-gui/
# make_skin_v2.py in Moreya-Internal) and has frame families 4 (tabs) and 5 (scrollbar thumb) and the plates scroll-up,
# scroll-down, thumb and selection. MOREYA_SKIN_SRC overrides the folder.
SKIN_V2 = assets_src_dir(ROOT) / "content-split/cs10-terrain-gui/skin-v2"
if os.environ.get("MOREYA_SKIN_SRC"):
    SKIN_V2 = Path(os.environ["MOREYA_SKIN_SRC"])
SHEET_SKIN = SKIN_V2.is_dir()
# the sheet skin paints every state of the button, tab and thumb centres: the atlas is taller (2048 x 2560)
ATLAS_H = 2560 if SHEET_SKIN else 2048
if SHEET_SKIN:
    SOURCES = SKIN_V2
SCALE = 4
STATES = {"Hover": 1, "Pushed": 2, "Disabled": 3}
PIECES = {
    "TopLeft": (0, 0, 88, 88), "TopRight": (424, 0, 512, 88),
    "BottomLeft": (0, 424, 88, 512), "BottomRight": (424, 424, 512, 512),
    "Top": (88, 0, 424, 88), "Bottom": (88, 424, 424, 512),
    "Left": (0, 88, 88, 424), "Right": (424, 88, 512, 424),
    "Middle": (88, 88, 424, 424), "Whole": (0, 0, 512, 512),
}


# Split the generated grid into separately committed frame and glyph source tiles.
def extract_tiles():
    if SHEET_SKIN:
        return
    for filename, prefix in (("frames.png", "frame"), ("glyphs.png", "glyph")):
        sheet = Image.open(SOURCES / filename).convert("RGBA")
        for row in range(4):
            for col in range(4):
                box = (col * sheet.width // 4, row * sheet.height // 4,
                       (col + 1) * sheet.width // 4, (row + 1) * sheet.height // 4)
                tile = sheet.crop(box).resize((512, 512), Image.Resampling.LANCZOS)
                tile.save(SOURCES / f"{prefix}-{row}-{col}.png")
    sheet = Image.open(SOURCES / "controls.png").convert("RGBA")
    # The painter left extra transparent space above the first row; use actual sprite bounds.
    for row, (top, bottom) in enumerate(((170, 415), (460, 735), (750, 985), (1035, 1135))):
        for col in range(4):
            box = (col * sheet.width // 4, top * sheet.height // 1254,
                   (col + 1) * sheet.width // 4, bottom * sheet.height // 1254)
            sheet.crop(box).save(SOURCES / f"control-{row}-{col}.png")


# Return the physical painted state, retaining the existing image naming contracts.
def image_state(name):
    if "__" in name and name.rsplit("__", 1)[1] in STATES:
        return STATES[name.rsplit("__", 1)[1]]
    if "Disabled" in name or "Locked" in name:
        return 3
    if any(word in name for word in ("Pushed", "Pressed", "Working")):
        return 2
    if any(word in name for word in ("Hover", "Highlight", "Selected", "Focus", "Learned")):
        return 1
    return 0


# Select the source family and actual asymmetric corner or edge of a named slice.
def frame_recipe(name):
    name = name.split("__", 1)[0]
    family = 3 if any(x in name for x in ("Button", "Thumb", "ResearchTile", "Checkbox", "IconSlot")) else 2
    if SHEET_SKIN and "TabButton" in name:
        family = 4
    if SHEET_SKIN and "Thumb" in name:
        family = 5
    if name.startswith(("Window", "TitleBar", "SysArea", "Menu", "PopupMenuFrame")):
        family = 1
    if name.startswith(("Forged", "HorizontalPipe", "VerticalPipe", "HudPlate")):
        family = 0
    plain = re.sub(r"Normal|Highlight|Hover|Pushed|Pressed|Selected", "", name)
    plain = plain.replace("Upper", "Top").replace("Lower", "Bottom")
    for piece in ("TopLeft", "TopRight", "BottomLeft", "BottomRight", "Top", "Bottom", "Left", "Right"):
        if piece in plain:
            return family, piece
    if any(x in plain for x in ("Middle", "Backdrop", "Background", "Brush", "Segment")):
        return family, "Middle"
    return family, "Whole"


# Identify glyphs whose silhouettes must survive the repaint rather than become panels.
def glyph_index(name):
    if name == "CheckboxMark":
        return 0
    if name.startswith("CloseButton"):
        return 1
    if name.startswith("RadioButton"):
        return 8 if name.endswith("Mark") else 9
    if name in ("ProgressBarLitSegment", "AltProgressBarLight"):
        return 10
    if name == "SelectionBrush":
        return 11
    if name == "MouseArrow":
        return 12
    if name in ("MouseTextBar", "EditBoxCaret"):
        return 13
    if name.startswith("Mouse"):
        return 14
    if name in ("OrbRing", "MinimapRing"):
        return 15
    if any(x in name for x in ("Scroll", "Spinner", "Sort", "PopupMenuArrow")) and "Thumb" not in name:
        for word, index in (("Up", 4), ("Down", 5), ("Left", 6), ("Right", 7)):
            if word in name:
                return index
    return None


# Mirror four stone quadrants so opposing centre-tile boundaries meet without seams.
def seamless_stone():
    tile = Image.open(SOURCES / "stone.png").convert("RGBA").resize((256, 256), Image.Resampling.LANCZOS)
    result = Image.new("RGBA", (512, 512))
    result.paste(tile, (0, 0))
    result.paste(tile.transpose(Image.Transpose.FLIP_LEFT_RIGHT), (256, 0))
    result.paste(tile.transpose(Image.Transpose.FLIP_TOP_BOTTOM), (0, 256))
    result.paste(tile.transpose(Image.Transpose.ROTATE_180), (256, 256))
    return result


# Cut painted sprites and frames, preserving the empty default cursor used with the existing 3D hand.
def render_tile(name, size, stone):
    base = name.split("__", 1)[0]
    if base == "MouseArrow":
        return Image.new("RGBA", size, (0, 0, 0, 0))
    state = image_state(name)
    family, piece = frame_recipe(base)
    frame = Image.open(SOURCES / f"frame-{family}-{state}.png").convert("RGBA")
    glyph = glyph_index(base)
    if SHEET_SKIN and base == "SelectionBrush":
        return Image.open(SOURCES / "selection.png").convert("RGBA").resize(size, Image.Resampling.LANCZOS)
    if SHEET_SKIN and "Thumb" in base and base.startswith(("MiniVert", "MiniHorz", "VertScroll", "HorzScroll")):
        # the sheet's scrollbar thumb: end caps are its ends, the middle a short strip, the whole is the thumb itself
        thumb = Image.open(SOURCES / "thumb.png").convert("RGBA")
        if "Horz" in base:
            thumb = thumb.transpose(Image.Transpose.ROTATE_90)
        length = thumb.height if "Vert" in base else thumb.width
        cut = {"Top": (0, 0.25), "Left": (0, 0.25), "Bottom": (0.75, 1.0), "Right": (0.75, 1.0), "Middle": (0.40, 0.50)}
        for word, (lo, hi) in cut.items():
            if word in base.replace("Thumb", "", 1):
                lo, hi = int(length * lo), int(length * hi)
                box = (0, lo, thumb.width, hi) if "Vert" in base else (lo, 0, hi, thumb.height)
                thumb = thumb.crop(box)
                break
        return thumb.resize(size, Image.Resampling.LANCZOS)
    if SHEET_SKIN and glyph in (4, 5, 6, 7) and "Thumb" not in base and base != "MouseArrow":
        # the scroll arrows are the plates of the sheet; left and right are the up plate turned
        up = Image.open(SOURCES / "scroll-up.png").convert("RGBA")
        plate = {4: up, 5: Image.open(SOURCES / "scroll-down.png").convert("RGBA"),
                 6: up.transpose(Image.Transpose.ROTATE_90), 7: up.transpose(Image.Transpose.ROTATE_270)}[glyph]
        return plate.resize(size, Image.Resampling.LANCZOS)
    if glyph is not None:
        sprite = Image.open(SOURCES / f"glyph-{glyph // 4}-{glyph % 4}.png").convert("RGBA")
        control = None
        if base.startswith("RadioButton"):
            control = 1 if base.endswith("Mark") else 0
        elif base == "CheckboxMark":
            control = 2
        elif base in ("ProgressBarLitSegment", "AltProgressBarLight"):
            control = 3
        if control is not None:
            sprite = Image.open(SOURCES / f"control-{control}-{state}.png").convert("RGBA")
        bounds = sprite.getbbox()
        if bounds:
            sprite = sprite.crop(bounds)
        if base == "ProgressBarLitSegment":
            sprite = sprite.crop((0, 0, sprite.width // 5, sprite.height))
        if base.startswith("CloseButton") or ("Scroll" in base and "Thumb" not in base) or base.startswith("Spinner"):
            result = frame.resize(size, Image.Resampling.LANCZOS)
            sprite.thumbnail((max(1, size[0] * 3 // 5), max(1, size[1] * 3 // 5)), Image.Resampling.LANCZOS)
            result.alpha_composite(sprite, ((size[0] - sprite.width) // 2, (size[1] - sprite.height) // 2))
            return result
        return sprite.resize(size, Image.Resampling.LANCZOS)
    if base in ("ButtonFrame", "ButtonHoverEffect", "ButtonPushedEffect", "ButtonDisabledEffect") or base.startswith("ResearchTile"):
        frame.paste((0, 0, 0, 0), PIECES["Middle"])
    if piece == "Middle" and SHEET_SKIN and family in (3, 4, 5):
        return frame.crop(PIECES["Middle"]).resize(size, Image.Resampling.LANCZOS)
    if piece == "Middle" and not base.startswith(("TitleBar", "SysArea")):
        return stone.resize(size, Image.Resampling.LANCZOS)
    if base.startswith("TitleBar") or base.startswith("SysArea"):
        end = "TopLeft" if base.endswith("Left") else "TopRight" if base.endswith("Right") else "Top"
        return frame.crop(PIECES[end]).resize(size, Image.Resampling.LANCZOS)
    if base == "ForgedBar":
        return frame.crop((0, 0, 512, 88)).resize(size, Image.Resampling.LANCZOS)
    box = PIECES[piece]
    # Two separately damaged stretches of each painted edge avoid repeating the same chips.
    if piece in ("Top", "Bottom"):
        left, top, right, bottom = box
        middle = (left + right) // 2
        box = (middle, top, right, bottom) if "__Edge2" in name else (left, top, middle, bottom)
    elif piece in ("Left", "Right"):
        left, top, right, bottom = box
        middle = (top + bottom) // 2
        box = (left, middle, right, bottom) if "__Edge2" in name else (left, top, right, middle)
    return frame.crop(box).resize(size, Image.Resampling.LANCZOS)


# Two small opaque fills with their own atlas size (not multiples of the skin density): LineFill (code draws the lines of
# the research tree with it) and SelectionFill (list selection). SelectionFill is the selected row of the sheet; LineFill has
# no picture on the sheet and keeps the earlier own image (linefill.png in the source folder).
def plain_fills():
    row = Image.open(SOURCES / ("selection.png" if SHEET_SKIN else "stone.png")).convert("RGB").convert("RGBA")
    line = Image.open(SOURCES / "linefill.png").convert("RGBA")
    return {"LineFill": line.resize((6, 6), Image.Resampling.LANCZOS),
            "SelectionFill": row.resize((48, 12), Image.Resampling.LANCZOS)}


# Image names with a state suffix that are not slots of their own (see main()).
KEPT_STATE_NAMES = (
    "ButtonBottomHighlight__Hover",
    "ButtonBottomHighlight__Pushed",
    "ButtonBottomPushed__Pushed",
    "ButtonLeftHighlight__Hover",
    "ButtonLeftHighlight__Pushed",
    "ButtonLeftPushed__Pushed",
    "ButtonRightHighlight__Hover",
    "ButtonRightHighlight__Pushed",
    "ButtonRightPushed__Pushed",
    "ButtonTopHighlight__Hover",
    "ButtonTopHighlight__Pushed",
    "ButtonTopPushed__Pushed",
    "MiniVertScrollBarSegment__Disabled",
    "MiniVertScrollDownNormal__Disabled",
    "MiniVertScrollThumbBottomHover__Hover",
    "MiniVertScrollThumbBottomNormal__Disabled",
    "MiniVertScrollThumbBottomNormal__Pushed",
    "MiniVertScrollThumbMiddleHover__Hover",
    "MiniVertScrollThumbMiddleNormal__Disabled",
    "MiniVertScrollThumbMiddleNormal__Pushed",
    "MiniVertScrollThumbTopHover__Hover",
    "MiniVertScrollThumbTopNormal__Disabled",
    "MiniVertScrollThumbTopNormal__Pushed",
    "MiniVertScrollUpNormal__Disabled",
    "WindowBottomEdge__Disabled",
    "WindowLeftEdge__Disabled",
    "WindowRightEdge__Disabled",
    "WindowTopEdge__Disabled",
    "WindowTopEdge__Edge2__Disabled",
)


# The outer band of the hover frame of OD/GameTabButton (section hover_outer of the look): name, left, top, width and
# height inside the ButtonHoverEffect tile, measured on its 240-pixel size. The band leaves out the inner band of the
# frame, so the hover frame does not cover the edge of the button picture.
HOVER_OUTER_TILE = 240
HOVER_OUTER_PARTS = (
    ("ButtonHoverOuterTop", 0, 0, 240, 21),
    ("ButtonHoverOuterBottom", 0, 216, 240, 24),
    ("ButtonHoverOuterLeft", 0, 21, 29, 195),
    ("ButtonHoverOuterRight", 210, 21, 30, 195),
)


# Place all rectangles in a deterministic skyline, sharing identical source recipes.
def pack_tiles(tiles):
    skyline = [(0, 0, 2048)]
    placements = {}
    for name, tile in sorted(tiles.items(), key=lambda item: (-item[1].height, -item[1].width, item[0])):
        width, height = tile.size
        candidates = []
        for index, (x, y, _) in enumerate(skyline):
            if x + width > 2048:
                continue
            span, top, end = 0, y, index
            while span < width and end < len(skyline):
                top = max(top, skyline[end][1])
                span += skyline[end][2]
                end += 1
            if span >= width and top + height <= ATLAS_H:
                candidates.append((top + height, x, index, top))
        if not candidates:
            raise ValueError(f"Painted atlas exceeds 2048x{ATLAS_H} at {name}")
        _, x, index, y = min(candidates)
        right = x + width
        remainder = []
        for sx, sy, sw in skyline:
            if sx + sw <= x or sx >= right:
                remainder.append((sx, sy, sw))
            elif sx + sw > right:
                remainder.append((right, sy, sx + sw - right))
        remainder.append((x, y + height, width))
        skyline = sorted(remainder)
        placements[name] = (x, y)
    return placements


# Build the atlas, image rectangles and doubled HUD surface from committed source PNGs.
def main():
    extract_tiles()
    slots = json.loads((SOURCES / "slots.json").read_text(encoding="utf-8"))
    definitions = {entry["name"]: entry for entry in slots}
    # Complete named nine-slice sets remain available for each shared frame role.
    families = ("HudPlate", "WindowFrame", "InsetPanel", "Button", "TabButton", "Checkbox",
                "Combobox", "EditBox", "Listbox", "ScrollbarTrack", "ScrollbarThumb",
                "ProgressBar", "Tooltip", "IconSlot")
    for family in families:
        for piece in PIECES:
            if piece == "Whole":
                continue
            width = 32 if piece in ("Top", "Bottom", "Middle") else 8
            height = 32 if piece in ("Left", "Right", "Middle") else 8
            base = family + piece
            for suffix in ("", "__Hover", "__Pushed", "__Disabled"):
                name = base + suffix
                if name not in definitions:
                    definitions[name] = {"name": name, "width": str(width), "height": str(height)}
                if piece in ("Top", "Bottom", "Left", "Right"):
                    definitions[base + "__Edge2" + suffix] = dict(definitions[name], name=base + "__Edge2" + suffix)
    for entry in slots:
        name = entry["name"]
        if frame_recipe(name)[1] in ("Top", "Bottom", "Left", "Right") and glyph_index(name) is None:
            definitions[name + "__Edge2"] = dict(entry, name=name + "__Edge2")
    # OD.looknfeel as the game reads it, with its own rows from the content packages
    look = content_packages.read_text(ROOT, "gui/OD.looknfeel")
    for name in sorted(set(re.findall(r"OpenDungeonsSkin/([A-Za-z0-9_]+)", look))):
        if "__" in name:
            definitions[name] = dict(definitions[name.split("__", 1)[0]], name=name)
    # state images that layouts, looks of other branches or code may draw: they exist whether or not the current look file
    # names them, so that no look change can remove an image from the skin
    for name in KEPT_STATE_NAMES:
        definitions[name] = dict(definitions[name.split("__", 1)[0]], name=name)
    for name, dimension in (("OrbRing", 256), ("MinimapRing", 512)):
        definitions[name] = {"name": name, "width": str(dimension // SCALE), "height": str(dimension // SCALE)}
    stone = seamless_stone()
    tiles, aliases, recipes = {}, {}, {}
    for name, entry in definitions.items():
        size = (int(entry["width"]) * SCALE, int(entry["height"]) * SCALE)
        recipe = (frame_recipe(name), image_state(name), glyph_index(name.split("__", 1)[0]), size, "__Edge2" in name)
        base = name.split("__", 1)[0]
        # Shared seamless centres need one rectangle per size, while painted rims retain their states.
        if frame_recipe(name)[1] == "Middle" and glyph_index(base) is None and not base.startswith(("TitleBar", "SysArea"))                 and not (SHEET_SKIN and frame_recipe(name)[0] in (3, 4, 5)):
            recipe = ("stone", size)
        # Whole frames have different compositing semantics, so retain their names.
        if base in ("ButtonFrame", "ButtonHoverEffect", "ButtonPushedEffect", "ButtonDisabledEffect", "ForgedBar") or base.startswith(("TitleBar", "SysArea", "ResearchTile")):
            recipe += (name.split("__", 1)[0],)
        if recipe in recipes:
            aliases[name] = recipes[recipe]
        else:
            recipes[recipe] = name
            tiles[name] = render_tile(name, size, stone)
    extra = plain_fills()
    tiles.update(extra)
    positions = pack_tiles(tiles)
    atlas = Image.new("RGBA", (2048, ATLAS_H))
    for name, tile in tiles.items():
        atlas.paste(tile, positions[name])
    atlas.save(content_gui("gui-skin") / "ODSkin.png")
    imageset = ET.Element("Imageset", autoScaled="true", imagefile="ODSkin.png", name="OpenDungeonsSkin",
                          nativeHorzRes="3200", nativeVertRes="2400", version="2")
    for name, entry in definitions.items():
        actual = aliases.get(name, name)
        x, y = positions[actual]
        attrs = {"name": name, "xPos": str(x), "yPos": str(y),
                 "width": str(int(entry["width"]) * SCALE), "height": str(int(entry["height"]) * SCALE)}
        for offset in ("xOffset", "yOffset"):
            if offset in entry:
                attrs[offset] = str(int(entry[offset]) * SCALE)
        ET.SubElement(imageset, "Image", attrs)
    for name, tile in extra.items():
        x, y = positions[name]
        ET.SubElement(imageset, "Image", {"name": name, "xPos": str(x), "yPos": str(y),
                                          "width": str(tile.width), "height": str(tile.height)})
    # the four sides of the outer band of the hover frame are rectangles inside the ButtonHoverEffect tile
    hover_x, hover_y = positions[aliases.get("ButtonHoverEffect", "ButtonHoverEffect")]
    hover_scale = int(definitions["ButtonHoverEffect"]["width"]) * SCALE / HOVER_OUTER_TILE
    for name, left, top, width, height in HOVER_OUTER_PARTS:
        ET.SubElement(imageset, "Image", {"name": name, "xPos": str(hover_x + round(left * hover_scale)),
                                          "yPos": str(hover_y + round(top * hover_scale)),
                                          "width": str(round(width * hover_scale)),
                                          "height": str(round(height * hover_scale))})
    ET.indent(imageset, space="    ")
    ET.ElementTree(imageset).write(content_gui("gui-skin") / "ODSkin.imageset", encoding="utf-8", xml_declaration=True)
    Image.open(SOURCES / "stone.png").convert("RGBA").resize((3548, 1774), Image.Resampling.LANCZOS).save(content_gui("core-gui") / "ODHudSurface.png")
    hud = ET.Element("Imageset", autoScaled="true", imagefile="ODHudSurface.png", name="ODHudSurface",
                     nativeHorzRes="2048", nativeVertRes="1536", version="2")
    ET.SubElement(hud, "Image", name="Stone", xPos="0", yPos="0", width="3548", height="1774")
    ET.indent(hud, space="    ")
    ET.ElementTree(hud).write(content_gui("core-gui") / "ODHudSurface.imageset", encoding="utf-8", xml_declaration=True)
    print(f"Painted skin: {len(definitions)} named images, 2048x{ATLAS_H}; HUD Stone: 3548x1774")


if __name__ == "__main__":
    main()
