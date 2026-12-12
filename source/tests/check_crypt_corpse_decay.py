"""Exercise production corpse animation and crypt placement without starting the game.

The probe gets the fly script and the model folders of the public tree and of the content packages
(scripts/content_packages.py) on its command line; without the content it is named as not checked and not compiled."""
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / 'scripts'))
import content_packages  # noqa: E402
import sound_events_stub  # noqa: E402
prefix = Path(os.environ['CMAKE_PREFIX_PATH'])
renderer = (repo / 'source/render/RenderManager.cpp').read_text()
crypt = (repo / 'source/rooms/RoomCrypt.cpp').read_text()


# Extract an unchanged production body for the placement and animation fixture.
def function(source, signature):
    start = source.index(signature)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


# creatures.cfg as the game reads it (its own rows from the content packages); a type whose model is not delivered yet
# shows its FallbackMeshName, as CreatureDefinition::getMeshName does
models = set()
for block in re.findall(r'\[Creature\](.*?)\[/Creature\]', content_packages.read_text(repo, 'config/creatures.cfg'), re.S):
    mesh = re.search(r'^\s*MeshName\s+(\S+)', block, re.M)
    if mesh is None:
        continue
    fallback = re.search(r'^\s*FallbackMeshName\s+(\S+)', block, re.M)
    if fallback is not None and content_packages.data_file(repo, 'models/' + mesh[1]) is None:
        models.add(fallback[1])
    else:
        models.add(mesh[1])
models = sorted(models)
probe = r'''
#include <Ogre.h>
#include <OgreDefaultHardwareBufferManager.h>
#include <OgreScriptCompiler.h>
#include <iostream>
#include <fstream>
#include <map>
#include <vector>
#define OD_LOG_ERR(x) do {} while(false)
int checks=0,failures=0;
//! \brief Records one named production behaviour assertion.
void check(bool pass,const char* label){++checks;if(!pass){++failures;std::cout<<"FAIL "<<label<<'\n';}}
//! \brief Compares equivalent quaternion signs without rejecting float identity.
bool sameRotation(const Ogre::Quaternion& a,const Ogre::Quaternion& b){
 // Component-space comparison avoids acos(dot(q,q)) rejecting q itself after float rounding.
 return std::min((a-b).Norm(),(a+b).Norm())<=1e-10f;
}
HELPERS
enum class GameEntityType {creature,other};
struct BuildingObject {};
namespace EntityAnimation {const std::string rot_anim="Rot",die_anim="Die";}
struct Room;
struct Tile {int x,y;Room* room=nullptr;int getX(){return x;}int getY(){return y;}Room* getCoveringRoom(){return room;}};
struct Player {bool getHasLost()const{return false;}};
struct Seat {Player* getPlayer(){return nullptr;}};
namespace SoundRelativeKeeperStatements {const std::string CryptFull="Keeper/CryptFull";}
struct GameMap {Tile destination{4,5};std::map<std::pair<int,int>,Tile*> extra;
 void fireKeeperLine(Player*,const std::string&){}
 Tile* getTile(int x,int y){if(x==4&&y==5)return &destination;std::map<std::pair<int,int>,Tile*>::iterator i=extra.find({x,y});return i==extra.end()?nullptr:i->second;}};
struct GameEntity {GameEntityType type=GameEntityType::creature;GameEntityType getObjectType(){return type;}
 std::string getName(){return "test";}};
//! \brief Supplies the corpse properties read by crypt delivery.
struct Creature:GameEntity {
 //! \brief Provides the worker flag used by the real admission gates.
 struct Definition {bool worker=false,undead=false;
  //! \brief Reports the fixture type's worker flag.
  bool isWorker()const{return worker;}
  //! \brief Reports the fixture type's undead flag (an undead leaves no crypt corpse).
  bool isUndead()const{return undead;}} definition;
 bool carried=false,decaying=false;double corpseTurns=83.25,decayTurns=-1;
 //! \brief Supplies the type for the production worker exclusion.
 Definition* getDefinition(){return &definition;}
 //! \brief Supplies the production decay exclusion flag.
 bool isCorpseDecaying()const{return decaying;}
 //! \brief Distinguishes reservations from delivered bodies on spot removal.
 bool isCorpseCarried()const{return carried;}
 Tile* tile=nullptr;std::string state,cleared;bool onTile=true;bool loop=true,idle=true;
 bool alive=false;bool isAlive(){return alive;}
 Tile* getPositionTile(){return tile;}
 void clearDestinations(const std::string& s,bool l,bool i){cleared=s;loop=l;idle=i;}
 void setAnimationState(const std::string& s,bool l,const Ogre::Vector3&,bool i){state=s;loop=l;idle=i;}
 void removeEntityFromPositionTile(){onTile=false;}void addEntityToPositionTile(){onTile=true;}
};
enum class ActiveSpotPlace {activeSpotCenter,other};
struct Room {void notifyActiveSpotRemoved(ActiveSpotPlace,Tile*){}};
struct RoomCrypt:Room {
 GameMap map;Seat seat;Seat* getSeat(){return &seat;}std::map<Tile*,Creature*> mRottingCreatures;
 std::map<Tile*,BuildingObject*> objects;const std::map<Tile*,BuildingObject*>& getBuildingObjects(){return objects;}
 RoomCrypt(){map.destination.room=this;}
 GameMap* getGameMap(){return &map;}std::string getName(){return "crypt";}
 Tile* getDeliveryTile(Tile*);bool hasCarryEntitySpot(GameEntity*);Tile* askSpotForCarriedEntity(GameEntity*);
 void notifyCarryingStateChanged(Creature*,GameEntity*);void notifyActiveSpotRemoved(ActiveSpotPlace,Tile*);
};
OFFSETS
ROOM_METHODS
int main(int argc,char** argv){try{
 check(sameRotation(Ogre::Quaternion::IDENTITY,-Ogre::Quaternion::IDENTITY),"quaternion sign does not change a rotation");
 check(!sameRotation(Ogre::Quaternion::IDENTITY,Ogre::Quaternion(Ogre::Radian(.001f),Ogre::Vector3::UNIT_X)),"rotation check rejects a genuine angular error");
 RoomCrypt room;Tile spot{4-OFFSET_TILE_X,5-OFFSET_TILE_Y},wrong{9,9};Creature carrier,corpse;
 carrier.tile=corpse.tile=&room.map.destination;
 room.mRottingCreatures[&spot]=&corpse;
 room.notifyCarryingStateChanged(&carrier,&corpse);
 check(corpse.state.empty()&&corpse.cleared.empty(),"delivery does not start decay or change the body pose");
 check(corpse.loop&&corpse.idle&&!corpse.onTile,"delivery unregisters the body without changing animation flags");
 check(corpse.corpseTurns==83.25&&corpse.decayTurns==-1,"delivery preserves the remaining fractional lie time");
 room.notifyActiveSpotRemoved(ActiveSpotPlace::activeSpotCenter,&spot);
 check(corpse.onTile&&corpse.state.empty()&&corpse.cleared.empty(),"removed crypt spot restores registration without restarting the phase");
 check(room.mRottingCreatures.empty(),"removed spot releases reservation");
 corpse.state="unchanged";corpse.onTile=true;corpse.carried=true;carrier.tile=&wrong;
 room.mRottingCreatures[&spot]=&corpse;room.notifyCarryingStateChanged(&carrier,&corpse);
 check(corpse.state=="unchanged"&&corpse.onTile,"interrupted delivery does not start decay");
 check(room.mRottingCreatures[&spot]==nullptr,"interrupted delivery frees reservation");
 room.mRottingCreatures[&spot]=&corpse;room.notifyActiveSpotRemoved(ActiveSpotPlace::activeSpotCenter,&spot);
 check(corpse.state=="unchanged","removing a reserved but unused spot leaves carried corpse unchanged");

 BuildingObject marker;RoomCrypt delivery;Tile grave{4,6},side{3,6,&delivery};Creature body;
 delivery.mRottingCreatures[&grave]=nullptr;delivery.map.extra[{3,6}]=&side;
 check(delivery.hasCarryEntitySpot(&body),"available empty delivery tile is advertised");
 body.alive=true;check(!delivery.hasCarryEntitySpot(&body),"crypt still rejects living creatures");body.alive=false;
 body.definition.worker=true;check(!delivery.hasCarryEntitySpot(&body),"crypt rejects workers");body.definition.worker=false;
 body.decaying=true;check(!delivery.hasCarryEntitySpot(&body)&&delivery.askSpotForCarriedEntity(&body)==nullptr,"decaying corpses cannot be newly delivered");body.decaying=false;
 delivery.objects[&delivery.map.destination]=&marker;
 check(delivery.askSpotForCarriedEntity(&body)==&side,"statue redirects reservation to free side tile");
 check(delivery.mRottingCreatures[&grave]==&body&&!delivery.hasCarryEntitySpot(&body),"one corpse reserves one grave");
 carrier.tile=&delivery.map.destination;body.tile=carrier.tile;
 delivery.notifyCarryingStateChanged(&carrier,&body);
 check(!delivery.mRottingCreatures[&grave]&&body.state.empty(),"old blocked tile is not accepted as new delivery");
 check(delivery.askSpotForCarriedEntity(&body)==&side,"interrupted reservation can be reused");
 carrier.tile=body.tile=&side;delivery.notifyCarryingStateChanged(&carrier,&body);
 check(body.state.empty()&&!body.onTile&&body.corpseTurns==83.25&&body.decayTurns==-1,"free side delivery preserves the corpse clock and pose");
 delivery.mRottingCreatures[&grave]=nullptr;delivery.objects[&side]=&marker;
 check(!delivery.hasCarryEntitySpot(&body)&&delivery.askSpotForCarriedEntity(&body)==nullptr,"blocked grave is never reserved");
 delivery.objects.clear();delivery.map.destination.room=nullptr;side.room=nullptr;
 check(delivery.getDeliveryTile(&grave)==nullptr,"delivery never targets another room or outside the map");

 Ogre::Root root("","","crypt-decay.log");
 Ogre::DefaultHardwareBufferManager buffers;
 Ogre::MaterialManager::getSingleton().initialise();
 Ogre::ParticleSystemManager::getSingleton()._initialise();
 root.loadPlugin(std::string(argv[2])+"/bin/Plugin_ParticleFX");
 Ogre::ResourceGroupManager& groups=Ogre::ResourceGroupManager::getSingleton();groups.createResourceGroup("Graphics");
 for(int folder=3;folder<argc;++folder)groups.addResourceLocation(argv[folder],"FileSystem","Graphics",true);
 groups.initialiseResourceGroup("Graphics");
 Ogre::SceneManager* scene=root.createSceneManager();
 for(const std::string model:{MODELS}){
  Ogre::Entity* entity=scene->createEntity(model,model,"Graphics");
  Ogre::Skeleton* skeleton=entity->getMesh()->getSkeleton().get();
  std::string pose=needsCreatureDropFallback(entity)?"Sleep":"Die";
  if(!skeleton->hasAnimation(pose))pose=skeleton->hasAnimation("Sleep")?"Sleep":"Idle";
  const std::string name=createCreatureDecayAnimation(entity,pose,80);
  check(name=="CorpseDecay"&&entity->hasAnimationState(name),"every configured creature gets a decay state");
  const Ogre::Animation* source=skeleton->getAnimation(pose);Ogre::Animation* decay=skeleton->getAnimation(name);
  check(decay->getLength()==80,"decay uses the configured turn duration");
  for(unsigned short bone=0;bone<skeleton->getNumBones();++bone){
   Ogre::TransformKeyFrame expected(nullptr,0);
   if(source->hasNodeTrack(bone))source->getNodeTrack(bone)->getInterpolatedKeyFrame(Ogre::TimeIndex(source->getLength()),&expected);
   for(float progress:{0.f,.5f,1.f}){
    Ogre::TransformKeyFrame actual(nullptr,0);decay->getNodeTrack(bone)->getInterpolatedKeyFrame(Ogre::TimeIndex(80*progress),&actual);
    check(sameRotation(actual.getRotation(),expected.getRotation()),"corpse retains final ground-pose rotation");
    check(actual.getTranslate().positionEquals(expected.getTranslate(),.0001f),"corpse retains final ground-pose translation");
    const float scale=skeleton->getBone(bone)->getParent()?1.f:1.f-.18f*progress;
    check(actual.getScale().positionEquals(expected.getScale()*scale,.0001f),"settling changes root scale only");
   }
  }
  const unsigned short count=skeleton->getNumAnimations();createCreatureDecayAnimation(entity,pose,80);
  check(skeleton->getNumAnimations()==count,"repeated decay reuses cached animation");
  Ogre::Entity* second=scene->createEntity(model+"_second",model,"Graphics");createCreatureDecayAnimation(second,pose,80);
  check(second->hasAnimationState(name),"another creature sharing the skeleton has its own animation state");
  scene->destroyEntity(second);scene->destroyEntity(entity);
 }
 // Material rendering is verified by the installed-renderer fixture separately.
 Ogre::MaterialManager::getSingleton().create("CorpseFlies","Graphics");
 std::ifstream stream(argv[1]);
 Ogre::DataStreamPtr data(new Ogre::FileStreamDataStream("CorpseDecay.particle",&stream,false));
 Ogre::ScriptCompilerManager::getSingleton().parseScript(data,"Graphics");
 Ogre::ParticleSystem* effect=scene->createParticleSystem("corpse","CorpseDecay");
 check(effect->getParticleQuota()==24,"fly count is bounded");
 check(effect->getNumEmitters()==1&&effect->getNumAffectors()==1,"fly script parses with emitter and movement affector");
 check(effect->getAffector(0)->getType()=="DirectionRandomiser","flies have animated erratic movement");
 check(effect->getEmitter(0)->getEmissionRate()>0,"swarm emits throughout corpse decay");
 check(effect->getMaterialName()=="CorpseFlies","flies use their winged silhouette, not blood flares");
 check(effect->getDefaultWidth()>=.1f&&effect->getDefaultHeight()>=.1f,"flies remain readable at dungeon-camera scale");
 scene->destroyParticleSystem(effect);root.destroySceneManager(scene);
 std::cout<<"CHECKS="<<checks<<" FAILURES="<<failures<<'\n';return failures?1:0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
'''
probe = probe.replace('HELPERS', '\n'.join(function(renderer, signature) for signature in (
    'bool needsCreatureDropFallback(', 'std::string createCreatureDecayAnimation(')))
probe = probe.replace('ROOM_METHODS', '\n'.join(function(crypt, signature) for signature in (
    'Tile* RoomCrypt::getDeliveryTile(', 'bool RoomCrypt::hasCarryEntitySpot(', 'Tile* RoomCrypt::askSpotForCarriedEntity(',
    'void RoomCrypt::notifyCarryingStateChanged(', 'void RoomCrypt::notifyActiveSpotRemoved(')))
probe = probe.replace('OFFSETS', '\n'.join(re.findall(r'^.*const.*OFFSET_TILE_[XY].*;$', crypt, re.M)))
probe = probe.replace('MODELS', ','.join('"' + model + '"' for model in models))
# The probe reads the models of the public tree and of every content and room package, and the fly script
model_folders = [str(folder) for folder in content_packages.data_folders(repo, 'models')]
particle = content_packages.data_file(repo, 'particles/CorpseDecay.particle')
absent = [model for model in models if content_packages.data_file(repo, 'models/' + model) is None]
if (particle is None or absent) and not content_packages.has_content(repo):
    content_packages.unchecked('check_crypt_corpse_decay', ['corpse decay probe (needs particles/CorpseDecay.particle and '
                                                            '%d models of the content)' % len(absent)])
    raise SystemExit(0)
particle = content_packages.resolve(repo, 'particles/CorpseDecay.particle')
with tempfile.TemporaryDirectory(prefix='odp-crypt-decay-') as directory:
    work = Path(directory)
    (work / 'check.cpp').write_text(sound_events_stub.stub() + probe)
    subprocess.run(['cl', '/nologo', '/EHsc', '/MD', '/std:c++17',
                    f'/I{prefix / "include/OGRE"}', 'check.cpp', '/Fecheck.exe', '/link',
                    f'/LIBPATH:{prefix / "lib"}', 'OgreMain.lib'], cwd=work, check=True, stdin=subprocess.DEVNULL, timeout=180)
    result = subprocess.run([str(work / 'check.exe'), str(particle), str(prefix)] + model_folders, cwd=work,
                            capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=180)
    print('\n'.join(line for line in result.stdout.splitlines() if 'CHECKS=' in line or 'FAIL ' in line))
    if result.returncode:
        print(result.stderr)
        result.check_returncode()
