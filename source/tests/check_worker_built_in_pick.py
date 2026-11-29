"""Check that a worker whose model carries its own pick gets no second pick from the code.

Ziv (Kobold.mesh) holds the pick of its own model, the submesh with the material ZivPickMeshy. Its skeleton has no bone
Pick any more, which the code used to recognise the built-in pick by, so RenderManager::rrCreateWorkerTool hung a
DwarfPick on Weapon_R as well: two picks in one hand. The code now also asks the mesh for that submesh.

Checked in the source: the material name, the helper hasBuiltInPick reads the material names of the submeshes as the
mesh file names them, and rrCreateWorkerTool returns before it makes the tool when the helper says so (next to the old
bone test, before the tool is created). With the content: Kobold.mesh has exactly the two submeshes KoboldMeshy and
ZivPickMeshy, and Kobold.skeleton has no bone Pick, so only the new test keeps the second pick away.

Fixed expected values of this branch (counted once): material ZivPickMeshy, submeshes of Kobold.mesh
['KoboldMeshy', 'ZivPickMeshy'], no bone Pick in Kobold.skeleton.

Call (from the repository root; OGRE_XML_CONVERTER or OgreXMLConverter on the PATH for the content part):
    python source/tests/check_worker_built_in_pick.py
"""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts'))
import content_packages  # noqa: E402

CHECK = 'check_worker_built_in_pick'
repo = Path(__file__).resolve().parents[2]
PICK_MATERIAL = 'ZivPickMeshy'
KOBOLD_SUBMESHES = ['KoboldMeshy', 'ZivPickMeshy']

failures = []


def check(ok, what):
    if not ok:
        failures.append(what)
        print('FAIL: ' + what)


def function(text, signature):
    """The definition that starts with signature, up to the first closing brace in column 0."""
    start = text.index(signature)
    return text[start:text.index('\n}\n', start) + 3]


render = (repo / 'source/render/RenderManager.cpp').read_text(encoding='utf-8').replace('\r\n', '\n')
check('const std::string BUILT_IN_PICK_MATERIAL = "%s";' % PICK_MATERIAL in render,
      'the built-in pick is the material %s' % PICK_MATERIAL)
helper = function(render, 'bool hasBuiltInPick(const Ogre::Entity& entity)')
check('mesh->getSubMesh(i)->getMaterialName() == BUILT_IN_PICK_MATERIAL' in helper,
      'the helper reads the material names the mesh file gives its submeshes')
tool = function(render, 'void RenderManager::rrCreateWorkerTool(Creature* curCreature)')
check('skeleton->hasBone("Pick") || hasBuiltInPick(*ent) || !skeleton->hasBone("Weapon_R"))\n        return;' in tool,
      'a worker with a built-in pick gets no tool pick')
check(tool.index('hasBuiltInPick(*ent)') < tool.index('createEntity(toolName, WORKER_TOOL_MESH)'),
      'the test comes before the tool pick is made')
# The bone Pick that put the built-in pick away by its scale is gone: the submeshes are hidden instead while Ziv sweeps
# and while it holds the pick of Lean or the sword of Sharpen
shows = function(render, 'void setBuiltInPickVisible(Ogre::Entity& entity, bool visible)')
check('mesh->getSubMesh(i)->getMaterialName() == BUILT_IN_PICK_MATERIAL' in shows and
      'entity.getSubEntity(i)->setVisible(visible);' in shows, 'only the submeshes of the built-in pick are shown or hidden')
broom = function(render, 'void RenderManager::updateCreatureCleaningBroom(Creature* creature)')
check('setBuiltInPickVisible(*mSceneManager->getEntity(bodyName), !sweeping);' in broom and
      broom.index('setBuiltInPickVisible') < broom.index('if(!sweeping)'), 'the built-in pick goes away while Ziv sweeps')
props = function(render, 'void RenderManager::updateClipProp(const std::string& objectName, const std::string& clip)')
check('setBuiltInPickVisible(*mSceneManager->getEntity(objectName), (clip != EntityAnimation::lean_anim) &&\n'
      '            (clip != EntityAnimation::sharpen_anim) && !EntityAnimation::holdsBroom(clip));' in props and
      props.index('setBuiltInPickVisible') < props.index('std::string meshName;'),
      'the built-in pick goes away in Lean and Sharpen and comes back with any other clip')


def convert(path, suffix):
    converter = os.environ.get('OGRE_XML_CONVERTER') or shutil.which('OgreXMLConverter') or 'OgreXMLConverter'
    with tempfile.TemporaryDirectory(prefix='odp-built-in-pick-') as directory:
        source = Path(directory) / ('item' + suffix)
        shutil.copyfile(path, source)
        target = Path(directory) / ('item' + suffix + '.xml')
        subprocess.run([converter, '-q', str(source), str(target)], cwd=directory, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, check=True)
        return ET.parse(target).getroot()


if not content_packages.has_content(repo):
    content_packages.unchecked(CHECK, ['Kobold.mesh submeshes', 'no bone Pick in Kobold.skeleton'])
else:
    roots = content_packages.packages(repo)
    models = Path(roots['creatures']) / 'models' if 'creatures' in roots else None
    if models is None or not (models / 'Kobold.mesh').is_file():
        check(False, 'the content has creatures/models/Kobold.mesh')
    else:
        mesh = convert(models / 'Kobold.mesh', '.mesh')
        materials = [s.get('material') for s in mesh.find('submeshes').findall('submesh')]
        check(materials == KOBOLD_SUBMESHES, 'Kobold.mesh has the submeshes %s, found %s' % (KOBOLD_SUBMESHES, materials))
        skeleton = convert(models / 'Kobold.skeleton', '.skeleton')
        names = [b.get('name') for b in skeleton.find('bones').findall('bone')]
        check('Pick' not in names, 'Kobold.skeleton has no bone Pick (the old test alone would not find the pick)')

if failures:
    print('%s: %d failure(s)' % (CHECK, len(failures)))
    raise SystemExit(1)
print('%s: ok' % CHECK)
