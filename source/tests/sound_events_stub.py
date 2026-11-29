"""A stand-in of sound/SoundEvents.h for the compiled probes of the check scripts.

The probes compile excerpts of the game sources without the sound library. Since the own missing sounds (package P6)
many functions call SoundEvents (a positioned sound at a tile, a creature or a place, an interface sound) and name the
families of SoundInterface; the probes put this text in front of their excerpts so those calls compile and do nothing.
The names of SoundInterface are read from the real header, so the stand-in always knows every family of it.
"""
import re
from pathlib import Path

HEADER = Path(__file__).resolve().parents[1] / 'sound' / 'SoundEvents.h'


def stub():
    """C++ text: SoundEvents and CreatureSteps (the footsteps the game mode runs) with functions that do nothing and
    SoundInterface with every family of the header."""
    header = HEADER.read_text(encoding='utf-8')
    interface = header[header.index('namespace SoundInterface'):]
    names = re.findall(r'const std::string (\w+) = ("[^"]*");', interface)
    lines = ['#include <string>',
             'class Creature;',
             'class Tile;',
             'namespace SoundEvents',
             '{',
             '    inline void fireAtTile(Tile&, const std::string&) {}',
             '    inline void fireAtCreature(const Creature&, const std::string&) {}',
             '    inline void playAt(const std::string&, float, float) {}',
             '    inline void playAtCreature(const std::string&, const Creature&) {}',
             '    inline void playInterface(const std::string&) {}',
             '    inline std::string spellEffectEndFamily(const std::string&) { return std::string(); }',
             '}',
             'namespace SoundInterface',
             '{']
    lines += ['    const std::string %s = %s;' % (name, value) for name, value in names]
    lines += ['}',
              'class GameMap;',
              'namespace CreatureSteps',
              '{',
              '    inline void update(GameMap*, double) {}',
              '    inline void clear() {}',
              '}',
              '']
    return '\n'.join(lines)
