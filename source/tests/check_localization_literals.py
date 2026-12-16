"""English string literals that a player could see in the C++ code (localization plan R4 acceptance).

Every text the game shows to the player comes from the language packages (Translation::tr, Translation::makeReference
or an "@<key>" in a layout). This check reads every .cpp and .h file under source/ except source/tests (text only, no
compile), removes the comments, splits the code into statements and collects the string literals. It drops the
literals of statements that only write a log, an assertion, an exception or the console of the developer, and the
literals that are no words: text keys, identifiers, file names and paths, CEGUI markup, format tokens. What remains is
reported:
  - every literal with two or more words, or one word with a space or a colon around it (a part of a text that is
    built by concatenation, for example "Strength " + value);
  - a single word that its statement shows: the argument of setText, a tooltip, a list item, a chat or event message
    or a message box, or the value of a variable named as a display text (...Text, ...Label, ...Title, ...Caption,
    ...Message, ...Display).
A tab separates the fields of a file format and joins no words. A reported literal is an error unless it is in the
fixed exception list EXCEPTIONS below (file, exact text as written in the code, one word for the reason). The reasons:
  debug      shown only in a developer window, overlay, console command or debug key, never in a normal game
  log        written to the log (through a variable or a list of messages, so the statement is not a log call)
  exception  the text of a crash or exception message, which stays English like the log
  save       part of a save, level, replay or configuration file format, or of a network protocol token
  tool       output or option of a command-line tool (raid simulation, level test, --help, headless game)
  fallback   the English text used only when the language files are missing or have no text for the key
  identifier an internal name or token (AI action, event, render target, config key, option of the render system)
  name       a proper name that stays the same in every language (the name of the game)
  code       source code (a shader, a Python script, a preprocessor error) or a colour markup, no words

Expected: 0 reported literals outside the exception list, and every exception is still found in its file (a stale
exception is an error, so the list stays exact). The number of exceptions per reason is fixed below
(EXPECTED_REASONS), counted once for this branch (418 exceptions; the log reason of the research Portal came with
the portal rule, the save reason of the herb bundles with the wing 2 chests and herbs). The check reads text only and
takes a few seconds.

Calls (from the repository root):
  python source/tests/check_localization_literals.py [--list]
--list prints every reported literal with its line, the listed ones with their reason, before the result.
"""
from pathlib import Path
import re
import sys
import time

repo = Path(__file__).resolve().parents[2]

# Statements that only write a log, an assertion, an exception or the developer console
TECHNICAL = re.compile(
    r'OD_LOG_|OD_ASSERT|LogManager|logMessage|\bthrow\b|std::cerr|std::cout|\bassert\s*\(|RunLevelTest::fail'
    r'|\bprintf\s*\(|\bfprintf\s*\(|static_assert|OGRE_EXCEPT|Ogre::Exception|CEGUI_THROW|BOOST_')
# A call that shows its texts to the player
SHOWS = re.compile(
    r'setText|setCaption|setTooltipText|setPlainTooltip|addItem|ListboxTextItem|EventMessage|chatServer|ChatMessage'
    r'|MessageBox|setProperty\s*\(\s*"(?:Text|Tooltip)|appendText|insertText|showMessage|setTitle|setFittedText')
# The literal is the (first or a later) argument of such a call
SHOW_CALL = re.compile(
    r'(?:setText|setCaption|setTooltipText|setPlainTooltip|addItem|ListboxTextItem|EventMessage|chatServer'
    r'|ChatMessage|MessageBoxW?|appendText|insertText|showMessage|setTitle|setFittedText)\s*\((?:[^()]|\([^()]*\))*'
    r'(?:(?:std::string|CEGUI::String|Gui::toCeguiText)\s*\(\s*)?$'
    r'|setProperty\s*\(\s*"(?:Text|TooltipText)"\s*,\s*(?:[\w:]+\(\s*)?$')
# The literal is given to a variable or constant named as a display text
TEXT_VARIABLE = re.compile(
    r'\b\w*(?:Text|TEXT|Label|LABEL|Title|TITLE|Caption|CAPTION|Message|MESSAGE|Display|DISPLAY)'
    r'\s*(?:\[\s*\])?\s*=\s*(?:\{\s*)?(?:std::string\s*\(\s*)?$')
KEY = re.compile(r'^@?[a-z0-9_]+(\.[a-z0-9_<>{}%-]*)+\.?$')
FILE_NAME = re.compile(r'(^|[/\\])[\w.*-]+\.[A-Za-z][\w]{0,7}$|^[\w.-]*/[\w./-]*$|^\.?[A-Za-z0-9_]+\.[a-z]{2,5}$')
MARKUP = re.compile(r"^(\s*\[[a-z-]+='[^']*'\]\s*)+$|^(tl|tr|bl|br):[0-9A-Fa-f]{8}")
FORMAT = re.compile(r'^[\s%0-9.+\-*/:;,=()<>|#\[\]{}&!?_\'"$^~@]*$')
WORD = re.compile(r'[A-Za-z]{2,}')
# Preprocessor lines without texts (an #include names a file); the line itself stays as an empty line
PREPROCESSOR = re.compile(r'^[ \t]*#[ \t]*(?:include|pragma|if|ifdef|ifndef|else|elif|endif|undef)\b[^\n]*', re.M)
LITERAL = re.compile(r'(?:u8|L|u|U)?"((?:[^"\\\n]|\\.)*)"')


def strip_comments(text):
    """The code without comments; string and character literals are kept, line breaks too."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < n and text[j] != c and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            out.append(text[i:j + 1])
            i = j + 1
        elif text.startswith('//', i):
            j = text.find('\n', i)
            i = n if j < 0 else j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append('\n' * text[i:j].count('\n'))
            i = j
        elif text.startswith('R"', i) and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == '_')):
            # a raw string literal: kept as one plain literal without its delimiters
            k = text.find('(', i)
            delimiter = ')' + text[i + 2:k] + '"'
            j = text.find(delimiter, k)
            j = n if j < 0 else j + len(delimiter)
            body = text[k + 1:j - len(delimiter)]
            out.append('"' + body.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"')
            out.append('\n' * body.count('\n'))
            i = j
        else:
            out.append(c)
            i += 1
    return ''.join(out)


def statements(code):
    """(first line, statement text) of every statement: the code split at ';' and at the braces of blocks."""
    result = []
    start = 0
    line = 1
    start_line = 1
    i = 0
    n = len(code)
    depth = 0
    while i < n:
        c = code[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < n and code[j] != c and code[j] != '\n':
                j += 2 if code[j] == '\\' else 1
            i = j + 1
            continue
        if c == '\n':
            line += 1
        elif c == '(':
            depth += 1
        elif c == ')':
            depth = max(0, depth - 1)
        elif c == ';' or ((c == '{' or c == '}') and depth == 0):
            result.append((start_line, code[start:i + 1]))
            start = i + 1
            start_line = line
        i += 1
    result.append((start_line, code[start:]))
    return result


def is_words(text):
    """True for a literal that is player text by its shape: two or more words, or a word with a space or a colon
    around it (a part of a concatenated text)."""
    # a tab separates the fields of a file format, it joins no words
    if '\\t' in text or '\t' in text:
        plain = text.replace('\\t', '\t')
        return any(' ' in field.strip() and WORD.search(field) for field in plain.replace('\\n', '\t').split('\t'))
    plain = text.replace('\\n', ' ')
    if not WORD.search(plain):
        return False
    stripped = plain.strip()
    if ' ' in stripped:
        return True
    # one natural word (no CamelCase identifier) with a space or a colon around it; a lowercase word with a colon and
    # nothing after it is the prefix of an identifier ("potion:" + id)
    word = stripped.rstrip(':')
    if plain == stripped and re.fullmatch(r'[a-z]+:', stripped):
        return False
    return (plain != stripped or stripped.endswith(':')) and re.fullmatch(r'[A-Z]?[a-z]+', word) is not None


def is_shown_word(statement, start, text):
    """True for a single word (no CamelCase identifier) that its statement shows: the literal is the argument of a
    function that shows a text, a value of a choice (?:) inside such a call, or the value given to a variable named
    as a display text."""
    if re.fullmatch(r'[A-Za-z][a-z]*(-[a-z]+)*[.!?:]?', text.strip()) is None:
        return False
    before = statement[max(0, start - 80):start]
    if SHOW_CALL.search(before):
        return True
    if TEXT_VARIABLE.search(before):
        return True
    return re.search(r'[?:]\s*$', before) is not None and SHOWS.search(statement) is not None


def is_technical_shape(text):
    """True for a literal that is no text by its shape: a key, a file name, markup or a format token."""
    stripped = text.strip()
    if KEY.match(stripped) or stripped.startswith('@'):
        return True
    if FILE_NAME.search(stripped) and ' ' not in stripped:
        return True
    if MARKUP.match(stripped):
        return True
    if FORMAT.match(stripped):
        return True
    return False


def scan(path):
    """[(line, text)] of the reported literals of one file."""
    code = PREPROCESSOR.sub('', strip_comments(path.read_text(encoding='utf-8', errors='replace')))
    rows = []
    for first_line, statement in statements(code):
        if '"' not in statement or TECHNICAL.search(statement):
            continue
        for match in LITERAL.finditer(statement):
            text = match.group(1)
            if not WORD.search(text) or is_technical_shape(text):
                continue
            if is_words(text) or is_shown_word(statement, match.start(), text):
                line = first_line + statement[:match.start()].count('\n')
                rows.append((line, text))
    return rows


# The literals that stay in the code: (file, exact text) -> reason. Counted once for this branch.
EXCEPTIONS = {
    ('source/ODApplication.cpp', 'Moreya '): 'name',
    ('source/ODApplication.cpp', 'Welcome to Moreya   Version:  '): 'debug',
    ('source/ai/AiActions.cpp', 'banner '): 'identifier',
    ('source/ai/AiActions.cpp', 'drop '): 'identifier',
    ('source/ai/AiActions.cpp', 'merchant '): 'identifier',
    ('source/ai/AiActions.cpp', 'pickup '): 'identifier',
    ('source/ai/AiActions.cpp', 'research '): 'identifier',
    ('source/ai/AiActions.cpp', 'room '): 'identifier',
    ('source/ai/AiActions.cpp', 'setting '): 'identifier',
    ('source/ai/AiActions.cpp', 'slap '): 'identifier',
    ('source/ai/AiActions.cpp', 'special '): 'identifier',
    ('source/ai/AiActions.cpp', 'spell '): 'identifier',
    ('source/ai/KeeperAIType.h', 'Wrong value'): 'identifier',
    ('source/creatureaction/CreatureActionCarryEntity.cpp', ', creature='): 'log',
    ('source/creatureaction/CreatureActionEatChicken.cpp', ', creature='): 'log',
    ('source/creatureaction/CreatureActionFight.cpp', ', creature='): 'log',
    ('source/creatureaction/CreatureActionFightFriendly.cpp', ', creature='): 'log',
    ('source/creatureaction/CreatureActionGrabEntity.cpp', ', creature='): 'log',
    ('source/creatureaction/CreatureActionHuntGhost.cpp', ' [/GhostHunt] [GhostHuntRuntime] '): 'save',
    ('source/creatureaction/CreatureActionHuntGhost.cpp', ' pickup '): 'save',
    ('source/creatureaction/CreatureActionUseRoom.cpp', ', creature='): 'log',
    ('source/creaturebehaviour/CreatureBehaviourManager.cpp', '# BehaviourName'): 'save',
    ('source/creaturemood/CreatureMoodManager.cpp', '# MoodModifierName'): 'save',
    ('source/creatureskill/CreatureSkillManager.cpp', '# SkillName'): 'save',
    ('source/creatureskill/CreatureSkillTree.cpp', "' in "): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', 'block not closed'): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', "cannot read '"): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', 'duplicate skill '): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', 'duplicate tier four skill '): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', 'incomplete [Skill] '): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', 'incomplete [Template] '): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', 'incomplete [TierFour] '): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', 'last block not closed'): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', 'line '): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', "unknown property '"): 'log',
    ('source/creatureskill/CreatureSkillTree.cpp', "unknown rank property '"): 'log',
    ('source/entities/Creature.cpp', 'Actions:'): 'debug',
    ('source/entities/Creature.cpp', 'Destinations ('): 'debug',
    ('source/entities/Creature.cpp', 'Position: '): 'debug',
    ('source/entities/Creature.cpp', 'Seat and team IDs: '): 'debug',
    ('source/entities/Creature.cpp', '\\nDebugging information'): 'debug',
    ('source/entities/Creature.cpp', '\\tNbCreatureEffects\\tN*CreatureEffects\\t[Appearance]\\t[Mana]\\t[SkillBuild]\\t[Items]\\t[Needs urge dirt /Needs]\\t[Wages missedWages /Wages]'): 'save',
    ('source/entities/Creature.cpp', '\\t[Captivity prisonMood tortureMood prisonBrokenTurns tortureBrokenTurns /Captivity]'): 'save',
    ('source/entities/Creature.cpp', '\\t[Corpse corpseTurns decayTurns /Corpse]'): 'save',
    ('source/entities/Creature.cpp', '\\t[Ko koTurnCounter arenaKnockOut /Ko]'): 'save',
    ('source/entities/Creature.cpp', '\\t[Possession keeperSeatId possessionTurns nbFollowers N*followerName /Possession]'): 'save',
    ('source/entities/Creature.cpp', '\\t[PossessionGroup leaderName /PossessionGroup]'): 'save',
    ('source/entities/Creature.cpp', '\\t[Spa spaMood relaxTurns mudTilesLeft /Spa]'): 'save',
    ('source/entities/Creature.cpp', '\\t[Thirst thirst tavernMood tavernMoodTurns drunk vomited hangoverTurns /Thirst]'): 'save',
    ('source/entities/Creature.cpp', 'spell'): 'identifier',
    ('source/entities/DirtPileEntity.cpp', 'blood'): 'save',
    ('source/entities/DirtPileEntity.cpp', 'bones'): 'save',
    ('source/entities/DirtPileEntity.cpp', 'none'): 'save',
    ('source/entities/DirtPileEntity.cpp', 'pile'): 'save',
    ('source/entities/DirtPileEntity.cpp', 'vomit'): 'save',
    ('source/entities/ItemDefinition.cpp', 'Bonus '): 'save',
    ('source/entities/ItemDefinition.cpp', 'Effect '): 'save',
    ('source/entities/ItemDefinition.cpp', '[Item]\\nId '): 'save',
    ('source/entities/ItemDefinition.cpp', '[Quality]\\nName '): 'save',
    ('source/entities/ItemDefinition.cpp', '\\nDisplay '): 'save',
    ('source/entities/ItemDefinition.cpp', '\\nGroup '): 'save',
    ('source/entities/ItemDefinition.cpp', '\\nPath '): 'save',
    ('source/entities/ItemDefinition.cpp', '\\nPrice '): 'save',
    ('source/entities/ItemDefinition.cpp', '\\nSlot '): 'save',
    ('source/entities/PotionDefinition.cpp', '[Herb]\\nId '): 'save',
    ('source/entities/PotionDefinition.cpp', '[Potion]\\nId '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nColour '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nDisplay '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nDuration '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nHerbs'): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nImage '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nKind '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nPrice '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nResearch '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nSize '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nStages '): 'save',
    ('source/entities/PotionDefinition.cpp', '\\nValue '): 'save',
    ('source/entities/Tile.cpp', ' - fullness='): 'log',
    ('source/entities/Tile.cpp', ' - seatId='): 'log',
    ('source/entities/Tile.cpp', ' - type='): 'log',
    ('source/entities/Tile.cpp', 'Dirt: '): 'debug',
    ('source/entities/Tile.cpp', 'Floodfill : '): 'log',
    ('source/entities/Tile.cpp', 'Fulness : '): 'debug',
    ('source/entities/Tile.cpp', 'SeatID : '): 'debug',
    ('source/entities/Tile.cpp', 'TileVisual : '): 'debug',
    ('source/entities/Tile.cpp', 'Type : '): 'debug',
    ('source/entities/Tile.cpp', 'Unknown FloodFillType type='): 'log',
    ('source/entities/Tile.cpp', 'Unknown tile type='): 'log',
    ('source/entities/Tile.cpp', 'posX\\tposY\\ttype\\tfullness\\tseatId(optional)\\tgoldDensity(optional, gold tiles only, seatId -1 if none)'): 'save',
    ('source/game/Campaign.cpp', '# Campaign progress. Do not edit while the game is running.\\n'): 'save',
    ('source/game/Campaign.cpp', 'Difficulty '): 'save',
    ('source/game/Campaign.cpp', 'Unlocked '): 'save',
    ('source/game/Campaign.cpp', 'Version '): 'save',
    ('source/game/CombatGroupManager.cpp', 'Group Id IsRaid SeatId RaidGroupId Leader Target FacingX FacingY LastLeaderX LastLeaderY Retreating RetreatX '): 'save',
    ('source/game/CombatGroupManager.cpp', 'RaidGroup RaidGroupId LeaderName | RaidMember CreatureName RaidGroupId Template | NextGroupId Id | '): 'save',
    ('source/game/CombatGroupManager.cpp', 'Mode SeatId manual|automatic | AlarmRunner SeatId CreatureName RoomX RoomY EnemyX EnemyY | '): 'save',
    ('source/game/CombatGroupManager.cpp', 'RetreatY RetreatSeconds RetreatCooldown NbMembers Member... ChosenLeader Alarm GatherX GatherY SearchX SearchY '): 'save',
    ('source/game/CombatGroupManager.cpp', 'AlarmSeconds AlarmQuietSeconds WaveId'): 'save',
    ('source/game/RaidManager.cpp', 'CreatureName | Loot ItemBagName'): 'save',
    ('source/game/RaidManager.cpp', ' | HerbBundle CreatureName Herb Count X Y | HerbsCarriedOff Units'): 'save',
    ('source/game/RaidManager.cpp', ' | Ectoplasm CreatureName SeatId X Y | EctoplasmCarriedOff Pieces'): 'save',
    ('source/game/RaidManager.cpp', 'EscapeShare Share|- | Group RaidGroupId LeaderName|- | Member RaidGroupId ClassName Level Name|- Template|- | '): 'save',
    ('source/game/RaidManager.cpp', 'Gate X Y RotationDegrees | Seats RaidSeatId TargetSeatId | Countdown NormalSeconds|- HardSeconds|- '): 'save',
    ('source/game/RaidManager.cpp', 'HellSeconds|- | Interval Seconds|- | '): 'save',
    ('source/game/RaidManager.cpp', 'Member... | Plundered CreatureName RoomName | Follower RaidGroupId CreatureName | Escaped RaidGroupId '): 'save',
    ('source/game/RaidManager.cpp', 'State Started GateOpen NextGroup SecondsToNext Lost OpenByKeeper | Arrived RaidGroupId LeaderName|- LeaderState NbMembers '): 'save',
    ('source/game/SandboxProgress.h', '# Sandbox realms you completed. One per line. Add a line to open the realm that follows it.\\n'): 'save',
    ('source/game/Seat.cpp', 'not allowed by the level'): 'log',
    ('source/game/Seat.cpp', 'parent missing'): 'log',
    ('source/game/Seat.cpp', 'tab needs more entries at level 1'): 'log',
    ('source/game/Seat.cpp', 'level 1 comes with the first claimed portal'): 'log',
    ('source/game/SeatData.cpp', '[id nullptr]'): 'log',
    ('source/game/SkillType.cpp', 'Unknown enum value:'): 'log',
    ('source/gamemap/GameMap.cpp', 'CLIENT ('): 'log',
    ('source/gamemap/GameMap.cpp', 'SERVER - '): 'log',
    ('source/gamemap/MapHandler.cpp', '  # The version of OpenDungeons which created this file (for compatibility reasons).\\n'): 'save',
    ('source/gamemap/MapHandler.cpp', ' # MapSizeX'): 'save',
    ('source/gamemap/MapHandler.cpp', ' # MapSizeY'): 'save',
    ('source/gamemap/MapHandler.cpp', '# EventName ScriptFile Trigger\\n'): 'save',
    ('source/gamemap/MapHandler.cpp', '# Map Size'): 'save',
    ('source/gamemap/MapHandler.cpp', '# Name PosX PosY OpenTurns NbGhosts (GhostName)*\\n'): 'save',
    ('source/gamemap/MapHandler.cpp', '# SeatId Name ClassName CreatureName PosX PosY Level LifeLeft State AssignedHunter\\n'): 'save',
    ('source/gamemap/MapHandler.cpp', '# SeatId Name MeshName PosX PosY PosZ opacity rotationAngle ItemInstanceLine\\n'): 'save',
    ('source/gamemap/MapHandler.cpp', '# kind creatureClass x y dirtLeft ageTurns'): 'save',
    ('source/gamemap/MapHandler.cpp', '# x y dirt'): 'save',
    ('source/gamemap/MapHandler.cpp', 'No name'): 'save',
    ('source/gamemap/TileContainer.cpp', ', TileDistanceNorth x='): 'log',
    ('source/gamemap/TileContainer.cpp', ', TileDistanceSouth x='): 'log',
    ('source/gamemap/TileContainer.cpp', ', squared='): 'log',
    ('source/gamemap/TileContainer.cpp', ', val='): 'log',
    ('source/gamemap/TileContainer.cpp', 'TileDistance x='): 'log',
    ('source/main.cpp', 'Allowed options'): 'tool',
    ('source/main.cpp', 'An exception has occurred!'): 'fallback',
    ('source/main.cpp', 'An unkownn exception has occurred!'): 'fallback',
    ('source/main.cpp', 'Help'): 'tool',
    ('source/main.cpp', 'Moreya'): 'name',
    ('source/main.cpp', 'Moreya version: '): 'tool',
    ('source/main.cpp', 'Unkown Exception'): 'fallback',
    ('source/main.cpp', 'produce help message'): 'tool',
    ('source/main.cpp', 'unknown exception'): 'exception',
    ('source/modes/EditorMode.cpp', 'Moreya '): 'identifier',
    ('source/modes/GameEditorModeConsole.cpp', '[Python exception] '): 'exception',
    ('source/modes/GameEditorModeConsole.cpp', "\\nimport sys as _sys\\nimport builtins as _builtins\\n_session_state = {\\n    'modules': dict(_sys.modules),\\n    'path': list(_sys.path),\\n    'argv': list(_sys.argv),\\n    'streams': (_sys.stdin, _sys.stdout, _sys.stderr, _sys.displayhook),\\n    'builtins': dict(vars(_builtins)),\\n    'embedded': {name: dict(vars(_sys.modules[name])) for name in ('cheats', 'my_sys')},\\n}\\ndel _sys, _builtins\\n"): 'code',
    ('source/modes/GameEditorModeConsole.cpp', "\\nimport sys as _sys\\nimport builtins as _builtins\\n_sys.stdin, _sys.stdout, _sys.stderr, _sys.displayhook = _session_state['streams']\\n_sys.path[:] = _session_state['path']\\n_sys.argv[:] = _session_state['argv']\\nfor _name, _values in _session_state['embedded'].items():\\n    vars(_session_state['modules'][_name]).clear()\\n    vars(_session_state['modules'][_name]).update(_values)\\n_sys.modules.clear()\\n_sys.modules.update(_session_state['modules'])\\n_builtins_state = vars(_builtins)\\n_builtins_state.clear()\\n_builtins_state.update(_session_state['builtins'])\\n"): 'code',
    ('source/modes/GameEditorModeConsole.cpp', 'import cheats'): 'code',
    ('source/modes/GameMode.cpp', 'Moreya '): 'identifier',
    ('source/modes/MenuModeCampaign.cpp', 'Moreya'): 'name',
    ('source/modes/MenuModeReplay.cpp', 'OpenDungeons V '): 'save',
    ('source/modes/SettingsWindow.cpp', 'Debug Layer'): 'identifier',
    ('source/modes/SettingsWindow.cpp', 'Reversed Z-Buffer'): 'identifier',
    ('source/modes/SettingsWindow.cpp', 'Separate Shader Objects'): 'identifier',
    ('source/modes/SettingsWindow.cpp', 'VSync Interval'): 'identifier',
    ('source/network/ContentPackageCheck.h', 'Missing content package(s): '): 'log',
    ('source/network/ODClient.cpp', 'OpenDungeons V '): 'save',
    ('source/network/ODPacket.h', ' / wire-7'): 'save',
    ('source/network/ODServer.cpp', ') disconnected state='): 'log',
    ('source/network/ODServer.cpp', 'Cannot execute console command'): 'log',
    ('source/network/ODServer.cpp', 'Client ('): 'log',
    ('source/network/ODServer.cpp', 'Client disconnected state='): 'log',
    ('source/network/ODServer.cpp', 'Inactive AI '): 'tool',
    ('source/network/ODServer.cpp', 'Keeper AI '): 'tool',
    ('source/network/ODServer.cpp', 'OpenDungeons V '): 'save',
    ('source/network/ODServer.cpp', 'Simulated keeper '): 'tool',
    ('source/network/ODServer.cpp', 'Simulated player '): 'tool',
    ('source/network/ODServer.cpp', "[font='MedievalSharp-10'][colour='FFF2C860']\\nDebugging information"): 'debug',
    ('source/network/ServerMode.cpp', 'Unexpected ServerMode='): 'log',
    ('source/render/CreatureAppearancePicture.cpp', 'cannot decode '): 'log',
    ('source/render/CreatureAppearancePicture.cpp', 'cannot read '): 'log',
    ('source/render/CreatureAppearancePicture.cpp', 'no valid whole-image catalog'): 'log',
    ('source/render/CreatureAppearancePicture.cpp', 'selected whole image is not listed'): 'log',
    ('source/render/CreatureAppearancePicture.cpp', 'texture creation failed: '): 'log',
    ('source/render/CreatureReactions.cpp', 'Bout:'): 'log',
    ('source/render/CreatureReactions.cpp', 'particle effect'): 'log',
    ('source/render/CreatureReactions.cpp', 'prop model'): 'log',
    ('source/render/CreatureReactions.cpp', 'prop sprite'): 'log',
    ('source/render/CreatureReactions.cpp', 'reaction event'): 'log',
    ('source/render/DungeonbookAppearanceConfig.cpp', ': AssetRoot not set, using the default asset folder'): 'log',
    ('source/render/DungeonbookAppearanceConfig.cpp', ': MaxCacheMegabytes not set, using the default'): 'log',
    ('source/render/DungeonbookAppearanceConfig.cpp', ': MaxCachedPictures not set, using the default'): 'log',
    ('source/render/DungeonbookAppearanceConfig.cpp', ': cannot open the Dungeonbook appearance config, using defaults'): 'log',
    ('source/render/DungeonbookAppearanceConfig.cpp', 'bad MaxCacheMegabytes, using the default'): 'log',
    ('source/render/DungeonbookAppearanceConfig.cpp', 'bad MaxCachedPictures, using the default'): 'log',
    ('source/render/DungeonbookAppearanceConfig.cpp', 'unknown entry '): 'log',
    ('source/render/DungeonbookQuirks.cpp', ', line dropped'): 'log',
    ('source/render/DungeonbookQuirks.cpp', ': cannot open the Dungeonbook quirks, no remarks are shown'): 'log',
    ('source/render/DungeonbookQuirks.cpp', 'expected feature tag and text separated by TAB, line dropped'): 'log',
    ('source/render/DungeonbookQuirks.cpp', 'repeated entry '): 'log',
    ('source/render/FrameStatistics.cpp', ': frames='): 'log',
    ('source/render/FrameStatistics.cpp', 'Frame stall: frame='): 'log',
    ('source/render/FrameStatistics.cpp', 'Game minute'): 'log',
    ('source/render/FrameStatistics.cpp', 'Game minute interrupted'): 'log',
    ('source/render/FrameStatistics.cpp', 'Game window hand movement'): 'log',
    ('source/render/FrameStatistics.cpp', 'Game window hand movement interrupted'): 'log',
    ('source/render/FrameStatistics.cpp', 'Menu hand movement'): 'log',
    ('source/render/FrameStatistics.cpp', 'Menu hand movement interrupted'): 'log',
    ('source/render/FrameStatistics.cpp', 'Window drag'): 'log',
    ('source/render/FrameStatistics.cpp', 'Window drag interrupted'): 'log',
    ('source/render/Gui.cpp', ' bl:'): 'code',
    ('source/render/Gui.cpp', ' br:'): 'code',
    ('source/render/Gui.cpp', ' tr:'): 'code',
    ('source/render/LoadingScreen.cpp', '#version 150\\nin vec4 vertex; in vec2 uv0; out vec2 pictureUV;'): 'code',
    ('source/render/LoadingScreen.cpp', '#version 150\\nuniform sampler2D picture; in vec2 pictureUV; out vec4 colour;'): 'code',
    ('source/render/LoadingScreen.cpp', 'void main(){colour=texture(picture,pictureUV);}'): 'code',
    ('source/render/LoadingScreen.cpp', 'void main(){gl_Position=vertex; pictureUV=uv0;}'): 'code',
    ('source/render/ODFrameListener.cpp', '\\nBatches: '): 'debug',
    ('source/render/ODFrameListener.cpp', '\\nCursor:  '): 'debug',
    ('source/render/ODFrameListener.cpp', '\\nElapsed time:  '): 'debug',
    ('source/render/ODFrameListener.cpp', '\\nTurn number:  '): 'debug',
    ('source/render/ODFrameListener.cpp', '\\naverage FPS: '): 'debug',
    ('source/render/ODFrameListener.cpp', '\\nbest FPS: '): 'debug',
    ('source/render/ODFrameListener.cpp', '\\nworse FPS: '): 'debug',
    ('source/render/ODFrameListener.cpp', 'last FPS: '): 'debug',
    ('source/render/PortraitCatalog.cpp', ': invalid portrait index row'): 'log',
    ('source/render/PortraitCatalog.cpp', 'Cannot open portrait catalog: '): 'log',
    ('source/render/PortraitCatalog.cpp', 'Missing portrait image: '): 'log',
    ('source/render/PortraitCatalogRegistry.cpp', ' is missing or invalid: '): 'log',
    ('source/render/PortraitCatalogRegistry.cpp', 'Portrait catalog of '): 'log',
    ('source/render/PortraitTint.cpp', "' has no colours"): 'log',
    ('source/render/PortraitTint.cpp', "' needs palette= or shift=, box= or ellipse=, hue=, sat= and val="): 'log',
    ('source/render/PortraitTint.cpp', "Region '"): 'log',
    ('source/render/PortraitTint.cpp', 'Region needs a name and settings'): 'log',
    ('source/render/PortraitTint.cpp', 'bad Colour numbers'): 'log',
    ('source/render/PortraitTint.cpp', "bad numbers in '"): 'log',
    ('source/render/PortraitTint.cpp', 'cannot open the portrait tint file, portraits stay unchanged'): 'log',
    ('source/render/PortraitTint.cpp', "expected key=value but found '"): 'log',
    ('source/render/PortraitTint.cpp', "palette '"): 'log',
    ('source/render/PortraitTint.cpp', "unexpected line '"): 'log',
    ('source/render/PortraitTint.cpp', "unknown key or wrong number of values in '"): 'log',
    ('source/render/PortraitTint.cpp', "unknown palette '"): 'log',
    ('source/render/RenderManager.cpp', '\\nAnimation: '): 'debug',
    ('source/render/RenderManager.cpp', '\\nBone: '): 'debug',
    ('source/render/RenderManager.cpp', '\\nNo skeleton for '): 'debug',
    ('source/render/RenderManager.cpp', '\\nmesh not available for '): 'debug',
    ('source/render/TerrainDrawBatch.cpp', 'Terrain batch view cells='): 'log',
    ('source/renderscene/RenderSceneMenu.cpp', ': frames='): 'log',
    ('source/renderscene/RenderSceneMenu.cpp', 'Menu flight '): 'log',
    ('source/rooms/Room.cpp', 'typeRoom\\tname\\tseatId\\tnumTiles\\t\\tSubsequent Lines: tileX\\ttileY'): 'save',
    ('source/rooms/RoomGhostRoom.cpp', 'ghost press'): 'log',
    ('source/rooms/RoomGhostRoom.cpp', 'mana still'): 'log',
    ('source/rooms/RoomGhostRoom.cpp', 'soul forge'): 'log',
    ('source/rooms/RoomMerchant.cpp', 'Merchant '): 'save',
    ('source/social/CreaturePosts.cpp', 'In a relationship'): 'fallback',
    ('source/social/CreaturePosts.cpp', "It's complicated"): 'fallback',
    ('source/social/CreaturePosts.cpp', 'Sworn enemies'): 'fallback',
    ('source/social/CreaturePosts.cpp', 'guard room'): 'fallback',
    ('source/social/CreaturePosts.cpp', 'lava spa'): 'fallback',
    ('source/social/CreaturePosts.cpp', 'toilet room'): 'fallback',
    ('source/social/CreaturePosts.cpp', 'torture chamber'): 'fallback',
    ('source/social/CreaturePosts.cpp', 'training hall'): 'fallback',
    ('source/social/SocialData.cpp', ' is already in another group'): 'log',
    ('source/social/SocialData.cpp', ' is dropped'): 'log',
    ('source/social/SocialData.cpp', ' needs scope and text'): 'log',
    ('source/social/SocialData.cpp', ' needs state or category, scope and text'): 'log',
    ('source/social/SocialData.cpp', 'AgeRange needs two numbers, min <= max'): 'log',
    ('source/social/SocialData.cpp', 'GenderWeights needs three weights (F M X), not all zero'): 'log',
    ('source/social/SocialData.cpp', 'Given needs a gender (F, M or X) and names'): 'log',
    ('source/social/SocialData.cpp', 'Group needs a name'): 'log',
    ('source/social/SocialData.cpp', '[/NameGroup] without [NameGroup]'): 'log',
    ('source/social/SocialData.cpp', '[NameGroup] inside a group, the previous group is dropped'): 'log',
    ('source/social/SocialData.cpp', 'cannot open the social names file, using built-in names'): 'log',
    ('source/social/SocialData.cpp', 'cannot open the social texts file, using built-in texts'): 'log',
    ('source/social/SocialData.cpp', 'class '): 'log',
    ('source/social/SocialData.cpp', 'duplicate group '): 'log',
    ('source/social/SocialData.cpp', 'empty scope or text'): 'log',
    ('source/social/SocialData.cpp', 'group without a name is dropped'): 'log',
    ('source/social/SocialData.cpp', 'line outside of a [NameGroup] block is ignored'): 'log',
    ('source/social/SocialData.cpp', 'missing [/NameGroup] at the end of the file, the last group is dropped'): 'log',
    ('source/social/SocialData.cpp', 'no name group found, using built-in names'): 'log',
    ('source/social/SocialData.cpp', 'no text found, using built-in texts'): 'log',
    ('source/social/SocialData.cpp', 'unknown key '): 'log',
    ('source/social/SocialGenerator.cpp', 'A mysterious minion from {hometown}.'): 'fallback',
    ('source/social/SocialGenerator.cpp', 'Dungeon Resident'): 'fallback',
    ('source/social/SocialGenerator.cpp', 'Post:'): 'fallback',
    ('source/social/SocialGenerator.cpp', 'loud noises'): 'fallback',
    ('source/social/SocialGenerator.cpp', 'quiet days'): 'fallback',
    ('source/traps/Trap.cpp', 'typeTrap\\tname\\tseatId\\tnumTiles\\t\\tSubsequent Lines: tileX\\ttileY\\tisActivated(0/1)\\t\\tSubsequent Lines: optional specific data'): 'save',
    ('source/traps/TrapDoor.cpp', ' KeyLock 1'): 'save',
    ('source/utils/ConfigManager.cpp', 'Blood Effects'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Debug Layer'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Dynamic Shadows'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Full Screen'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Keyboard Grab'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Mouse Grab'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Music Volume'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'OpenGL 3+ Rendering Subsystem'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Reversed Z-Buffer'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Separate Shader Objects'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'UI Scale'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'VSync Interval'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'Video Mode'): 'identifier',
    ('source/utils/ConfigManager.cpp', 'sRGB Gamma Conversion'): 'identifier',
    ('source/utils/ConfigManager.h', 'Blood Effects'): 'identifier',
    ('source/utils/ConfigManager.h', 'Dynamic Shadows'): 'identifier',
    ('source/utils/ConfigManager.h', 'Full Screen'): 'identifier',
    ('source/utils/ConfigManager.h', 'Keyboard Grab'): 'identifier',
    ('source/utils/ConfigManager.h', 'Mouse Grab'): 'identifier',
    ('source/utils/ConfigManager.h', 'Music Volume'): 'identifier',
    ('source/utils/ConfigManager.h', 'Pan Speed'): 'identifier',
    ('source/utils/ConfigManager.h', 'UI Scale'): 'identifier',
    ('source/utils/ConfigManager.h', 'Video Mode'): 'identifier',
    ('source/utils/ConfigManager.h', 'Zoom Levels'): 'identifier',
    ('source/utils/ConfigManager.h', 'Zoom Max Height'): 'identifier',
    ('source/utils/ConfigManager.h', 'Zoom Min Height'): 'identifier',
    ('source/utils/ConfigManager.h', 'Zoom Speed'): 'identifier',
    ('source/utils/ContentPackages.cpp', 'The content of Moreya is missing (content packages: {packages}). The game data of '): 'fallback',
    ('source/utils/ContentPackages.cpp', 'quits now.'): 'fallback',
    ('source/utils/ContentPackages.cpp', 'this build holds the game code only; the content comes with the game on Steam. Point the environment '): 'fallback',
    ('source/utils/ContentPackages.cpp', 'variable {variable} at the folder of the content packages, or install the game with its content. The game '): 'fallback',
    ('source/utils/FrameRateLimiter.cpp', 'Frame limiter sleep samples='): 'log',
    ('source/utils/Helper.cpp', ' bl:'): 'code',
    ('source/utils/Helper.cpp', ' br:'): 'code',
    ('source/utils/Helper.cpp', ' tr:'): 'code',
    ('source/utils/RaidSimGoalPlayer.cpp', ' claimable '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', ' dig '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', ' seen '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', ' walk '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', 'break '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', 'claim portal '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', 'clear '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', 'defeat seat '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', 'heart of seat '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', 'kill '): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', 'kill all enemies'): 'tool',
    ('source/utils/RaidSimGoalPlayer.cpp', 'objective '): 'tool',
    ('source/utils/RaidSimulation.cpp', '# keeper='): 'tool',
    ('source/utils/RaidSimulation.cpp', '# level='): 'tool',
    ('source/utils/RaidSimulation.cpp', '# openGoals='): 'tool',
    ('source/utils/RaidSimulation.cpp', '# result='): 'tool',
    ('source/utils/ResourceManager.cpp', '/Library/Application Support/'): 'identifier',
    ('source/utils/ResourceManager.cpp', 'Debug: a computer keeper plays the human seat in --raid-sim'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: campaign difficulty (easy, medium, normal, hard, hell) --raid-sim plays the level at: the computer keepers without own level get it and the raid uses its countdown'): 'tool',
    ('source/utils/ResourceManager.cpp', "Debug: comma-separated creature classes of a reference keeper force that --raid-sim places at the attacked keeper's dungeon heart when the gate opens"): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: file the turn lines of --raid-sim are written to (default raid-sim.tsv)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: game time in seconds for --run-level (default 120)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: in --raid-sim a model keeper drops his fighters into the fight with the hand, as often as the hand rules allow'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: in --raid-sim with --raid-sim-keeper-ai the keeper of the human seat also pursues the goals of the level (test player of the build time)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: level of the creatures of --raid-sim-force (default 1)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: plays the given level with a raid headless (no window, no network) for --seconds of game time with the random seed --seed and writes one line per turn to --raid-sim-out (tools/balance/raid_sim.py runs it)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: scenario set up by --run-level on the first turn (ignored-enemies: writes the combat state of fighters near enemies to run-level-scenario.txt; return-to-menu / editor-return-to-menu: plays the level as a game / opens it in the editor, leaves to the main menu after --seconds and passes after the menu frames)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: seed of the random generator for --run-level (not 0); also writes the game state to run-level-state.txt'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: shows the main menu scene for the given number of seconds, prints a MENUTEST line and exits'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: starts a local game on the given level file, runs it for --seconds, triggers the win and exits with a result code'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Debug: the hand limit of campaign levels applies to every keeper in --raid-sim'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Launches the game on server mode and opens the given level from custom levels path'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Launches the game on server mode and opens the given level from official levels path'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Launches the game on server mode and opens the given saved game'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Sets appData to the given path (where logs, replays, ... are saved)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Sets the creator for this map to connect to the master server. server/servercustom/serversave option needs to be on'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Sets the log level (between 0=Trivial and 3=Critical)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Sets the port used. Note that the port is used for both single and multi player'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Starts the given relay helper program for lobby multiplayer (see the design document NETWORK-TRANSPORT.md of the content repository)'): 'tool',
    ('source/utils/ResourceManager.cpp', 'Unknown platform!'): 'code',
    ('source/utils/ResourceManager.cpp', 'log file to use'): 'tool',
    ('source/utils/RunLevelTest.cpp', ' : no victory: the campaign did not record the level as won'): 'tool',
    ('source/utils/RunLevelTest.cpp', ' : run error: unhandled exception: '): 'tool',
    ('source/utils/RunLevelTest.cpp', ' : timeout: no result within '): 'tool',
    ('source/utils/RunLevelTest.cpp', ' although all main goals were set as reached'): 'tool',
    ('source/utils/RunLevelTest.cpp', ' error(s) logged up to turn '): 'tool',
    ('source/utils/RunLevelTest.cpp', ' error(s) logged while loading'): 'tool',
    ('source/utils/RunLevelTest.cpp', ' in the level'): 'tool',
    ('source/utils/RunLevelTest.cpp', ' is not on the map'): 'tool',
    ('source/utils/RunLevelTest.cpp', ' left to the main menu, '): 'tool',
    ('source/utils/RunLevelTest.cpp', ' main menu frames and '): 'tool',
    ('source/utils/RunLevelTest.cpp', ' other menu frames without a destroyed camera'): 'tool',
    ('source/utils/RunLevelTest.cpp', ' s (watchdog)'): 'tool',
    ('source/utils/RunLevelTest.cpp', ' s game time'): 'tool',
    ('source/utils/RunLevelTest.cpp', ', no errors, all main goals reached, triggered win reported'): 'tool',
    ('source/utils/RunLevelTest.cpp', ', victory message shown, campaign end message shown in place of the map'): 'tool',
    ('source/utils/RunLevelTest.cpp', ', victory message shown, campaign map shows the next level '): 'tool',
    ('source/utils/RunLevelTest.cpp', ', victory message shown, campaign map shows the next wing locked ('): 'tool',
    ('source/utils/RunLevelTest.cpp', 'RECOVERY serverFighterTurns='): 'tool',
    ('source/utils/RunLevelTest.cpp', 'creature '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'exit code '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'frames avgFps '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'level loaded, ran '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'level loaded, victory reported by the level goals after '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'load error: '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'load error: no registered goals for the human seat'): 'tool',
    ('source/utils/RunLevelTest.cpp', 'no creature '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'no creature class '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'no reachable free tile near '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'no victory: the campaign map appeared without the victory message'): 'tool',
    ('source/utils/RunLevelTest.cpp', 'no victory: the campaign map does not show the level as won'): 'tool',
    ('source/utils/RunLevelTest.cpp', 'no victory: the campaign map shows no unlocked next level'): 'tool',
    ('source/utils/RunLevelTest.cpp', 'no victory: the player seat failed a goal (defeated) after '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'no victory: win was refused after '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'placed '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'run error: '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'run error: after leaving the played mode the frame loop still updates a render target '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'run error: no human player in the game'): 'tool',
    ('source/utils/RunLevelTest.cpp', 'run error: the played mode ended before the test left it'): 'tool',
    ('source/utils/RunLevelTest.cpp', 'scenario '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'scenario error: '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'seat '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'turn '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'usage error: unknown scenario '): 'tool',
    ('source/utils/RunLevelTest.cpp', 'whose viewport shows a destroyed camera'): 'tool',
    ('source/utils/SafeSave.h', 'could not back up the old file: '): 'log',
    ('source/utils/SafeSave.h', 'could not check the old file: '): 'log',
    ('source/utils/SafeSave.h', 'could not replace the old file: '): 'log',
    ('source/utils/SafeSave.h', 'exception while saving: '): 'log',
    ('source/utils/SafeSave.h', 'exception while writing: '): 'log',
    ('source/utils/SafeSave.h', 'the map could not be written'): 'log',
    ('source/utils/StackTraceUnix.cpp', ' from '): 'log',
    ('source/utils/StackTraceUnix.cpp', '), address is '): 'log',
    ('source/utils/StackTraceUnix.cpp', '[bt]: ('): 'log',
    ('source/utils/StackTraceUnix.cpp', 'signal '): 'log',
    ('source/utils/StackTraceWinMSVC.cpp', '[unknown file]'): 'log',
    ('source/utils/StackTraceWinMSVC.cpp', '[unknown function]'): 'log',
    ('source/utils/StackTraceWinMSVC.cpp', '[unknown module]'): 'log',
    ('source/utils/StackTraceWinMinGW.cpp', 'Failed to init bfd from '): 'log',
    ('source/utils/StackTraceWinMinGW.cpp', 'Failed to open bfd from '): 'log',
    ('source/utils/StackTraceWinMinGW.cpp', 'Failed to read symbols from '): 'log',
    ('source/utils/StackTraceWinMinGW.cpp', '[unknown file]'): 'log',
    ('source/utils/StackTraceWinMinGW.cpp', '[unknown module]'): 'log',
    ('source/utils/Translation.cpp', ' is given twice'): 'log',
    ('source/utils/Translation.cpp', ': empty key'): 'log',
    ('source/utils/Translation.cpp', ': key '): 'log',
    ('source/utils/Translation.cpp', ": no '=' in the line"): 'log',
}
# Exceptions per reason, counted once for this branch (save 78 with the ectoplasm lines of the raid, feature/wing3-code)
EXPECTED_REASONS = {'code': 14, 'debug': 24, 'exception': 2, 'fallback': 20, 'identifier': 46, 'log': 141, 'name': 3, 'save': 78, 'tool': 91}


def main():
    started = time.monotonic()
    show_all = '--list' in sys.argv[1:]
    found = {}
    errors = []
    files = 0
    for path in sorted(repo.joinpath('source').rglob('*')):
        if path.suffix not in ('.cpp', '.h') or 'tests' in path.relative_to(repo / 'source').parts:
            continue
        files += 1
        name = path.relative_to(repo).as_posix()
        for line, text in scan(path):
            found.setdefault((name, text), []).append(line)
            listed = (name, text) in EXCEPTIONS
            if show_all:
                print('%s:%d: %s%s' % (name, line, text, '' if not listed else '   [%s]' % EXCEPTIONS[(name, text)]))
            if not listed:
                errors.append('%s:%d: player-visible English literal "%s"' % (name, line, text))
    for (name, text), reason in sorted(EXCEPTIONS.items()):
        if (name, text) not in found:
            errors.append('%s: listed exception "%s" (%s) is no longer found' % (name, text, reason))
    reasons = {}
    for reason in EXCEPTIONS.values():
        reasons[reason] = reasons.get(reason, 0) + 1
    if reasons != EXPECTED_REASONS:
        errors.append('exceptions per reason %s, expected %s' % (sorted(reasons.items()),
                                                                 sorted(EXPECTED_REASONS.items())))
    seconds = time.monotonic() - started
    if errors:
        for error in errors:
            print('FAIL ' + error)
        print('FAILED: %d errors in %d files (%.1f s)' % (len(errors), files, seconds))
        return 1
    print('OK: %d files, 0 unlisted literals, %d listed exceptions (%.1f s)' % (files, len(EXCEPTIONS), seconds))
    return 0


if __name__ == '__main__':
    sys.exit(main())
