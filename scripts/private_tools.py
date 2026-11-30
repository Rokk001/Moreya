"""Private asset tools for the check scripts.

The generators and converters of the own meshes, textures, clips and icons are private: they lie in the folder
tools/moreya-assets of the private Moreya-Internal repository, with the layout they had in this tree (tools/... and
scripts/... below that folder). The folder is the one named by the environment variable MOREYA_TOOLS_DIR (an empty value
means: no private tools), else tools/moreya-assets of a Moreya-Internal checkout next to this repository. Without it a
check names the private tools as not checked, as it does for the content packages.
"""
import os
from pathlib import Path

TOOLS_VARIABLE = 'MOREYA_TOOLS_DIR'
INTERNAL_CHECKOUT = 'Moreya-Internal'
TOOLS_SUBFOLDER = 'tools/moreya-assets'


# The folder that holds the private asset tools, or None when it is not present.
def tools_folder(repo):
    repo = Path(repo)
    if TOOLS_VARIABLE in os.environ:
        value = os.environ[TOOLS_VARIABLE].strip()
        return Path(value) if value and Path(value).is_dir() else None
    candidate = repo.resolve().parent / INTERNAL_CHECKOUT / TOOLS_SUBFOLDER
    return candidate if candidate.is_dir() else None


# The file of a private tool given by its path in this tree's layout (for example tools/gen_spell_bolt.py), or None
# when the private tools are not present. The returned path may not exist: the caller checks it.
def tool_file(repo, name):
    folder = tools_folder(repo)
    return None if folder is None else folder / name


# Names of the given private tools that are missing; prints the tools as not checked when the private tools are absent.
def missing(repo, check, names):
    folder = tools_folder(repo)
    if folder is None:
        print('%s: private tools not present, not checked: %s' % (check, ', '.join(names)))
        return []
    return [name for name in names if not (folder / name).is_file()]
