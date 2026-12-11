#!/usr/bin/env python3
"""Check the [Info] Description lines of the 5 campaign level files of wing 1 (no compile, no game start).

The levels of wing 1 (wings 2 to 6 are designed new and have no package yet) and their rows come from the content repository (scripts/campaign_packages.py); the
public tree holds no wing, so without it no level is checked (named as not checked) and only the public part of the
old warden table is.

Every level file of the campaign has exactly one Description line in its [Info] block, written as one plain text line
for the raid campaign: a story level names its dungeon title, the guild of its raid and the Moreya gate; a bonus level
names its chamber title and that no raid comes (wings 1 and 2, which bring bands and never raids: that no band comes,
and none of their descriptions names a raid); the tutorial of wing 1 names its title. No description names an old
warden of the former campaign or the word warden, and none calls the Ziv a worker. The expected titles and guilds are
fixed here (structure and guild table of the raid campaign), counted once on this branch; the old wardens are the 31
Warden values of the former Campaign.cfg.
"""
import os
import re
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import campaign_packages  # noqa: E402

#: Story level file -> (dungeon title, guild of its raid): the 3 of wing 1 come from the content repository
#: (checks/campaign_descriptions.json, in campaign order); the public tree holds no wing.
STORY = []
#: Bonus level file -> chamber title: the bonus level of wing 1 comes from the content repository.
BONUS = []
#: Tutorial level file -> title: the tutorial of wing 1 comes from the content repository.
TUTORIAL = []
#: The wardens of the former campaign (names without their titles), 31 entries: the 15 names the public tree
#: may hold; the 16 names that are also paid campaign names come from the content repository.
OLD_WARDENS = [
    'Tobin Marsh',
    'Bram Tull',
    'Osric Vane',
    'Wren',
    'Ysolde Dunn',
    'Oswin',
    'Cassia Thorne',
    'Hald',
    'Ivo Strand',
    'Mora Fenwick',
    'Varn',
    'Sable',
    'Dorian Silt',
    'Aurel',
    'Castellan',
]
#: The rows of the content packages; without them no level is checked and wings 1 to 6 must be missing
CONTENT = campaign_packages.content_data(ROOT, "campaign_descriptions")
if CONTENT is not None:
    STORY += [tuple(row) for row in CONTENT["story"]]
    BONUS += [tuple(row) for row in CONTENT["bonus"]]
    TUTORIAL += [tuple(row) for row in CONTENT["tutorial"]]
    OLD_WARDENS += CONTENT["old_wardens"]

#: Wings that bring bands, gangs and troupes and never raids (the number of the package folder wing<N> of the level):
#: their descriptions never name a raid, and a bonus chamber of them says BAND_BONUS_TEXT instead of NO_RAID_TEXT
BAND_WINGS = (1, 2)
BAND_BONUS_TEXT = "No band"
NO_RAID_TEXT = "No raid"
RAID_WORD = re.compile(r"\braids?\b", re.I)

#: Longest description in characters, so that it stays one readable line.
MAX_LENGTH = 240


def names_of(warden):
    """The full name and the first name of an old warden, as whole-word patterns."""
    parts = warden.split()
    return [re.compile(r"\b%s\b" % re.escape(warden), re.I), re.compile(r"\b%s\b" % re.escape(parts[0]), re.I)]


def wing_of(path):
    """The wing of a level file: the number of its package folder wing<N>, None outside a wing package."""
    match = re.match(r"^wing(\d+)$", os.path.basename(os.path.dirname(str(path))))
    return int(match.group(1)) if match else None


def description_lines(path):
    """The Description lines inside the [Info] block of a level file. The description is a reference to an English
    text of the language files; the check reads that text."""
    with open(path, "r", encoding="utf-8") as handle:
        text = handle.read()
    match = re.search(r"\[Info\](.*?)\[/Info\]", text, re.S)
    if match is None:
        return None
    return [campaign_packages.resolve_text(ROOT, line.rstrip("\r")[len("Description\t"):])
            for line in match.group(1).split("\n") if line.startswith("Description\t")]


def main():
    """Checks every description and reports each failure."""
    started = time.monotonic()
    failures = []
    # With the content: the levels of wings 1 and 2 (wing 2 counted once on feature/wing2-campaign-levels)
    expected = (6, 2, 1, 31) if CONTENT is not None else (0, 0, 0, 15)
    if (len(STORY), len(BONUS), len(TUTORIAL), len(OLD_WARDENS)) != expected:
        failures.append("the fixed tables must hold %d story levels, %d bonus levels, %d tutorial and %d old wardens"
                        % expected)
    if CONTENT is None and campaign_packages.missing_wings(ROOT) != [1, 2, 3, 4, 5, 6]:
        failures.append("without content packages wings 1 to 6 must be missing")
    if CONTENT is None:
        print("campaign descriptions: content not present, not checked: the descriptions of the campaign levels")
    patterns = [(warden, pattern) for warden in OLD_WARDENS for pattern in names_of(warden)]
    # The guild of a story level, None for a bonus level (no raid), "" for the tutorial (no raid, no bonus chamber)
    entries = ([(name, title, guild) for name, title, guild in STORY] +
               [(name, title, None) for name, title in BONUS] + [(name, title, "") for name, title in TUTORIAL])
    for name, title, guild in entries:
        path = campaign_packages.level_path(ROOT, name)
        relative = os.path.relpath(str(path), ROOT).replace("\\", "/")
        lines = description_lines(str(path))
        if lines is None or len(lines) != 1:
            failures.append("%s must have exactly one Description line in [Info]" % relative)
            continue
        text = lines[0]
        if not text.strip() or text != text.strip() or "\t" in text or len(text) > MAX_LENGTH:
            failures.append("%s: the description must be one plain line of at most %d characters" % (relative, MAX_LENGTH))
        if any(ord(char) > 126 for char in text):
            failures.append("%s: the description must be plain text" % relative)
        if title not in text:
            failures.append("%s: the description must name its title %s" % (relative, title))
        if guild:
            if guild not in text or "Moreya gate" not in text:
                failures.append("%s: the description must name the %s and the Moreya gate" % (relative, guild))
        band_wing = wing_of(path) in BAND_WINGS
        if band_wing and RAID_WORD.search(text):
            failures.append("%s: the description names a raid, but wings 1 and 2 bring bands" % relative)
        if guild is None and band_wing and BAND_BONUS_TEXT not in text:
            failures.append("%s: the description of a bonus chamber of wings 1 and 2 must say that no band comes"
                            % relative)
        elif guild is None and not band_wing and NO_RAID_TEXT not in text:
            failures.append("%s: the description of a bonus chamber must say that no raid comes" % relative)
        if re.search(r"\bwardens?\b", text, re.I):
            failures.append("%s: the description names a warden" % relative)
        for warden, pattern in patterns:
            if pattern.search(text):
                failures.append("%s: the description names the old warden %s" % (relative, warden))
                break
        if re.search(r"\bworkers?\b", text, re.I):
            failures.append("%s: the description calls the Ziv a worker" % relative)

    print('ODP_TEST_PHASE {"name":"descriptions","seconds":%.2f}' % (time.monotonic() - started))
    for failure in failures:
        print("FAIL " + failure)
    if failures:
        return 1
    print("campaign level descriptions: %d raid levels, %d chambers and %d tutorial, no old warden: PASS"
          % (len(STORY), len(BONUS), len(TUTORIAL)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
