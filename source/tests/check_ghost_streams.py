"""Compile real ghost, box, corpse, crypt, hunter and seat save/packet bodies.

Execution is compiler-gated; optional-block and malformed-record assertions are never skipped.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_ghost_rules import function, read, run_probe
from check_corpse_rules import corpse_fixture

# Build the real codecs around independent identity and storage services.
def stream_fixture():
    """Supply world services and unprimed streams for the production codecs and restore body."""
    code = '#include <iomanip>\n#include <limits>\n' + corpse_fixture()
    # The class mapping of older files (resolveLoadedClassName) is checked by check_old_save_successors.py; here every
    # class stays as saved
    code = code.replace('struct GameMap{', 'struct RenderedMovableEntity;struct GhostBoxEntity;\nstruct GameMap{GhostBoxEntity* pickupBox=nullptr;'
        'std::string resolveLoadedClassName(const std::string& className,const Seat*){return className;}', 1)
    code = code.replace('GhostEntity* getEntityFromTypeAndName(GameEntityType,const std::string& name);',
        'RenderedMovableEntity* getEntityFromTypeAndName(GameEntityType,const std::string& name);', 1)
    code = code.replace(function(code, 'GhostEntity* GameMap::getEntityFromTypeAndName('), '', 1)
    code = code.replace('struct RenderedMovableEntity{', r'''struct RenderedMovableEntity{
 //! \brief Dispatches the real pickup restore position lookup to the ghost or box stub.
 virtual const Ogre::Vector3& getPosition()const=0;
''', 1)
    code = code.replace('void setAnimationState(const std::string& value,bool,const Ogre::Vector3&,bool){animation=value;}',
        r'''Ogre::Vector3 restoredFacing;bool restoredLoop=false,restoredReset=true;
 //! \brief Observes facing and restart flags without implementing pickup restoration.
 void setAnimationState(const std::string& value,bool loop,const Ogre::Vector3& direction,bool reset){animation=value;restoredFacing=direction;restoredLoop=loop;restoredReset=reset;}''', 1)
    code = code.replace('{"GhostRiseSeconds",1.5}', '{"GhostPutInSeconds",2},{"GhostRiseSeconds",1.5}', 1)
    code = code.replace('static const Vector3 ZERO;', 'Vector3 operator-(const Vector3& other)const{return Vector3(x-other.x,y-other.y,z-other.z);}static const Vector3 ZERO;')
    code = code.replace('rot_anim="Rot";', 'rot_anim="Rot",beam_anim="Beam",throw_anim="Throw",empty_anim="Empty";')
    code = code.replace('std::vector<Seat*> seats;', 'std::vector<Seat*> seats;std::vector<Room*> rooms;')
    code = code.replace(' int getMapSizeY()const{return 8;}', 'int getMapSizeY()const{return 8;}std::vector<Room*> getRoomsByType(RoomType type){std::vector<Room*> result;for(Room* room:rooms)if(room->type==type)result.push_back(room);return result;}')
    code = code.replace('RoomType type=RoomType::other;Seat* seat=nullptr;', 'RoomType type=RoomType::other;Seat* seat=nullptr;std::string name;')
    code = code.replace(' RoomType getType()const{return type;}', 'const std::string& getName()const{return name;}RoomType getType()const{return type;}')
    code = code.replace(' Creature()=default;', r'''
 std::deque<Ogre::Vector2> savedPath;
 //! \brief Receives the real restored walk path and selected pose.
 void setWalkPath(const std::string& value,const std::string&,bool,bool,const std::vector<Ogre::Vector2>& path,bool,bool){animation=value;savedPath.assign(path.begin(),path.end());}
 //! \brief Observes restored public hunter appearance refresh.
 void refreshGhostHuntVisuals(){}
 //! \brief Reports whether the hunter still walks (the real delivery check reads it on load).
 bool moving=false;bool isMoving()const{return moving;}
 //! \brief Exposes the exact path written by the production hunter codec.
 const std::deque<Ogre::Vector2>& getWalkQueue()const{return savedPath;}
 Creature()=default;
''')
    ghost = read('source/entities/GhostEntity.cpp')
    for sig in ['    const char* stateName(', '    bool readState(', 'void GhostEntity::exportToStream(',
            'bool GhostEntity::importFromStream(', 'void GhostEntity::exportToPacket(', 'void GhostEntity::importFromPacket(',
            'void GhostEntity::exportToPacketForUpdate(', 'void GhostEntity::updateFromPacket(']:
        code += function(ghost, sig)
    crypt = read('source/rooms/RoomCrypt.cpp')
    code += function(crypt,'void RoomCrypt::exportToStream(')+function(crypt,'bool RoomCrypt::importFromStream(')
    code += r'''
//! \brief Retains only the real box continuation fields and unchanged base codec services.
struct GhostBoxEntity:RenderedMovableEntity{GameMap* map=nullptr;Seat* seat=nullptr;bool server=true,onMap=true,deleted=false;std::string mName="box",mAssignedHunter;double mOpenTurns=0;Ogre::Vector3 mPosition;std::vector<std::string> mGhostNames;
 //! \brief Returns box authority.
 bool getIsOnServerMap()const{return server;}
 //! \brief Returns whether the box is lying on the map.
 bool getIsOnMap()const{return onMap;}
 //! \brief Returns its controlled world.
 GameMap* getGameMap()const{return map;}
 //! \brief Returns its keeper.
 Seat* getSeat()const{return seat;}
 //! \brief Restores its keeper.
 void setSeat(Seat* value){seat=value;}
 //! \brief Returns its exact identity.
 const std::string& getName()const{return mName;}
 //! \brief Returns its exact position.
 const Ogre::Vector3& getPosition()const{return mPosition;}
 //! \brief Returns its tile.
 Tile* getPositionTile(){return map->getTile(int(mPosition.x),int(mPosition.y));}
 //! \brief Records removal without invalidating observations.
 void removeFromGameMap(){onMap=false;}
 //! \brief Records deferred deletion.
 void deleteYourself(){deleted=true;}
 //! \brief Runs the actual box opening code.
 void doUpkeep();
 //! \brief Runs the actual box save writer.
 void exportToStream(std::ostream&)const;
 //! \brief Runs the actual box save reader.
 bool importFromStream(std::istream&);
 //! \brief Runs the actual box creation writer.
 void exportToPacket(ODPacket&,const Seat*)const;
 //! \brief Runs the actual box creation reader.
 void importFromPacket(ODPacket&);
 //! \brief Runs the actual box update writer.
 void exportToPacketForUpdate(ODPacket&,Seat*);
 //! \brief Runs the actual box update reader.
 void updateFromPacket(ODPacket&);
};
//! \brief Resolves typed identities without implementing any pickup or restore behavior.
RenderedMovableEntity* GameMap::getEntityFromTypeAndName(GameEntityType type,const std::string& name){
 if(type==GameEntityType::ghostBoxEntity)return pickupBox!=nullptr&&pickupBox->getName()==name?pickupBox:nullptr;
 if(type==GameEntityType::ghostEntity)for(GhostEntity* ghost:ghosts)if(ghost->mName==name)return ghost;
 return nullptr;
}
//! \brief Supplies the actual saved hook-slot lookup contract.
struct RoomGhostRoom:Room{size_t restoredSlot=0;Tile* standing=nullptr;Tile* anchor=nullptr;
 //! \brief Returns a controlled reserved hook index.
 size_t getHunterHookSlot(const Creature&)const{return 7;}
 //! \brief Records the exact restored hook slot and equipment state.
 void restoreHunter(Creature&,Tile*,bool,size_t slot){restoredSlot=slot;}
 //! \brief Records exact restored standing tile and occupied cauldron anchor.
 void restoreCauldron(Creature&,Tile* stand,Tile* at,bool){standing=stand;anchor=at;}
};
//! \brief Stores every hunter continuation field used by the real codec.
struct CreatureActionHuntGhost{Creature& mCreature;uint32_t mState=0;std::string mTarget,mHookRoom,mReviveTarget,mEmptyRoom;int mHookX=0,mHookY=0;int64_t mLastTimedTurn=-1;double mTurns=0,mRepathTurns=0;size_t mHookSlot=0;bool mEquipped=false,mRestoring=false,mRegistered=false,interrupted=false;std::string mBeamTarget;RoomGhostRoom* equipment=nullptr;std::vector<std::string> mGhosts,mReviveGhosts;std::vector<Ogre::Vector2> mLoadedPath;Tile* mDestination=nullptr;Tile* mEmptyAnchor=nullptr;bool mPutIn=false;bool mPickUpWalked=false,mPickingUp=false;
 //! \brief Binds this saved action to its owner.
 CreatureActionHuntGhost(Creature& creature):mCreature(creature){}
 //! \brief Uses the saved exact hook slot in an unbound continuation.
 RoomGhostRoom* hookRoom()const{return equipment;}
 //! \brief Observes an impossible loaded equipment continuation.
 void interrupt(){interrupted=true;}
 //! \brief Executes original loaded walk and Beam/Throw/Empty restoration.
 void restore();
 //! \brief Executes the original check whether the hunter stands at the cauldron delivering (decision 865).
 bool isTransferring()const;
 //! \brief Executes the original full hunter writer.
 void exportToStream(std::ostream&)const;
 //! \brief Executes the original full hunter reader.
 bool importFromStream(std::istream&);
};
'''
    box = read('source/entities/GhostBoxEntity.cpp')
    for sig in ['void GhostBoxEntity::doUpkeep(', 'void GhostBoxEntity::exportToStream(', 'bool GhostBoxEntity::importFromStream(',
            'void GhostBoxEntity::exportToPacket(', 'void GhostBoxEntity::importFromPacket(',
            'void GhostBoxEntity::exportToPacketForUpdate(', 'void GhostBoxEntity::updateFromPacket(']:
        code += function(box,sig)
    hunter = read('source/creatureaction/CreatureActionHuntGhost.cpp')
    code += function(hunter,'void CreatureActionHuntGhost::exportToStream(')+function(hunter,'bool CreatureActionHuntGhost::importFromStream(')
    code += function(hunter,'Ogre::Vector3 facing(')+function(hunter,'GhostEntity* ghostNamed(')+function(hunter,'RoomGhostRoom* roomNamed(')+function(hunter,'void CreatureActionHuntGhost::restore(')
    code += function(hunter,'bool CreatureActionHuntGhost::isTransferring(')
    seat = read('source/game/Seat.cpp')
    # A new game and a seat saved before the ghost room both start on the ghost press, the research apparatus
    # (decision 800 replaces the G2 mana still start rule; a locked press works as the mana still)
    assert 'GhostProduct mGhostProduct = GhostProduct::research;' in read('source/game/SeatData.h')
    seat_import = function(seat,'    if(str == "[GhostBells]")')+function(seat,'    if(str == "[GhostRoom]")')
    seat_start = seat.index('    os << "[GhostBells]')
    seat_end = seat.index('    os << "[Merchant]',seat_start)
    seat_save = seat[seat_start:seat_end]
    creature = read('source/entities/Creature.cpp')
    corpse_import = ''.join(function(creature,sig) for sig in ['        if(appearanceToken.compare(0, CORPSE_CARRIER_SAVE_LABEL.size()',
        '        if(appearanceToken == "CorpseDeathPending=1")','        if(appearanceToken == "CorpseConsumed=1")',
        '        if(appearanceToken == "[GhostRevival]")','        if(appearanceToken == "[Corpse]")'])
    final_start = creature.index('    // Apply last so arbitrary tag order')
    final_end = creature.index('    return true;',final_start)
    corpse_final = creature[final_start:final_end]
    save_start = creature.index('    if(!isAlive())', creature.index('void Creature::exportToStream('))
    save_end = creature.index('    for(const std::unique_ptr<CreatureAction>& action',save_start)
    corpse_save = creature[save_start:save_end]
    code += r'''
//! \brief Supplies strict numeric conversion to the real corpse block.
namespace Helper{
 //! \brief Reads the original HP string value.
 double toDouble(const std::string& value){return std::stod(value);}}
const std::string CORPSE_CARRIER_SAVE_LABEL="CorpseCarrier=";const std::string MOOD_DECISION_SAVE_OPEN="[MoodDecision]",MOOD_DECISION_SAVE_CLOSE="[/MoodDecision]",MOOD_COUNTERS_SAVE_OPEN="[MoodCounters]",MOOD_COUNTERS_SAVE_CLOSE="[/MoodCounters]";const double THIRST_STATE_MAX=100;
//! \brief Runs only the real optional seat blocks with legacy defaults and unrelated-tag preservation.
struct SeatRecord{double mEctoplasmLevels=0;GhostProduct mGhostProduct=GhostProduct::mana;bool mGhostRevive=true;std::set<std::string> mGhostBellTargets;
 //! \brief Writes real seat blocks using only the precision selected by production code.
 void save(std::ostream& os)const{SEAT_SAVE}
 //! \brief Reads the actual optional blocks in either order.
 bool load(std::istream& is){std::string str;if(!(is>>str))return false;while(true){SEAT_IMPORT
  if(str=="[GhostRoom]"||str=="[GhostBells]")continue;
  if(str=="[Other]"){if(!(is>>str)||str!="[/Other]"||!(is>>str))return false;continue;}return str=="EndSeat";}}
};
//! \brief Supplies a creature type without mood definitions, so the real writer skips its stored-mood block.
struct MoodDefinitionStub{std::vector<int> mMoods;
 //! \brief Returns the (empty) mood definitions of the type.
 const std::vector<int>& getCreatureMoods()const{return mMoods;}};
//! \brief Supplies a running mood effect record for the members the real writer names.
struct CreatureMoodEffect{std::string mName;double mStrength=0,mTurnsLeft=0;};
//! \brief Retains exact corpse clocks, transient markers and the revival thirst; the first revival value is the special mood of old saves, read and dropped.
struct CorpseRecord{int32_t mNbTurnsPrison=0,mNbTurnsTorture=0;double mCorpseTurns=0,mDecayTurns=-1,mThirst=0,mSavedRevivalThirst=0,mStoredMood=0;unsigned int mDeathCounter=1;bool mIsCarried=false,mGhostRevived=false,mRevivalThirstFromSave=false,mMoodPrimed=false;std::string mHpString="0",mCorpseCarrierName;
 MoodDefinitionStub mDefinitionData;MoodDefinitionStub* mDefinition=&mDefinitionData;std::vector<CreatureMoodEffect> mMoodEffects;std::map<std::string,double> mMoodProblems;std::map<std::string,uint32_t> mMoodDirtRooms;std::map<std::string,int32_t> mMoodRelationPairs;
 //! \brief Supplies the leave clock, rampage and problem counter members the real writer names.
 bool mLeaveClockRunning=false;double mLeaveClockSeconds=0,mRampageSecondsLeft=0;int32_t mRampageHitTurns=0,mRampagePileTurns=0,mRampageTargetX=-1,mRampageTargetY=-1,mNbTurnsOutOfWork=0,mNbTurnsInHand=0,mNbTurnsWithoutBattle=0,mNbTurnsTortureMood=0;std::vector<int64_t> mSlapTurns;
 //! \brief True while a rampage has game seconds left.
 bool isRampaging()const{return mRampageSecondsLeft>0;}
 //! \brief Reports the dead saved record to the real writer.
 bool isAlive()const{return mHpString=="max"||std::stod(mHpString)>0;}
 //! \brief Writes original corpse and revival blocks at full precision.
 void save(std::ostream& os)const{os<<std::setprecision(17);CORPSE_SAVE}
 //! \brief Reads actual optional tags and applies original transient-state precedence.
 bool load(std::istream& is){bool corpseConsumed=false,corpseDeathPending=false;std::string appearanceToken;
  while(is>>appearanceToken){CORPSE_IMPORT
   if(appearanceToken=="[Other]"){if(!(is>>appearanceToken)||appearanceToken!="[/Other]")return false;continue;}
   if(appearanceToken!="EndCreature")return false;break;}CORPSE_FINAL return true;}
};
'''.replace('SEAT_SAVE',seat_save).replace('SEAT_IMPORT',seat_import).replace('CORPSE_SAVE',corpse_save).replace('CORPSE_IMPORT',corpse_import).replace('CORPSE_FINAL',corpse_final)
    return code

# Exercise complete records, exact fractional counters, legacy boundaries and rejection paths.
def main():
    """Check exact fractional seat saves, codecs, malformed records and pickup restoration."""
    code = stream_fixture()+r'''
//! \brief Runs the real serializers with nondefault continuation data and old-save sentinels.
int main(){
 GameMap map;Seat seat;map.seats.push_back(&seat);for(int y=0;y<8;++y)for(int x=0;x<8;++x){Tile& tile=map.tiles[{x,y}];tile.x=x;tile.y=y;}
 for(GhostState phase:{GhostState::rising,GhostState::floating,GhostState::beamed,GhostState::boxed,GhostState::dissolving}){
  GhostEntity first;first.map=&map;first.seat=&seat;first.mState=phase;first.mLifeLeft=123.125;first.mStateTurns=.375;first.mHowlTurns=7.625;first.mAssignedHunter="hunter";first.mScaredCreatures={"scared1","scared2"};first.mPosition=Ogre::Vector3(2.25f,3.5f,0);first.mWalkQueue={Ogre::Vector2(3,3),Ogre::Vector2(4,3)};
  std::stringstream stream;first.exportToStream(stream);GhostEntity second;second.map=&map;check(second.importFromStream(stream),"ghost full save");near(second.mLifeLeft,123.125,"remaining life exact");near(second.mStateTurns,.375,"rise dissolve phase exact");near(second.mHowlTurns,7.625,"howl continuation exact");check(second.mState==phase&&second.mAssignedHunter=="hunter"&&second.mScaredCreatures==first.mScaredCreatures&&second.mWalkQueue.size()==2,"ghost states identities scared set and rest path");
  ODPacket packet;first.exportToPacket(packet,&seat);GhostEntity client;client.map=&map;client.importFromPacket(packet);check(packet.cursor==packet.tokens.size(),"ghost creation consumes symmetric fields");near(client.mHowlTurns,7.625,"ghost creation howl");first.mLifeLeft=75.875;first.mStateTurns=1.125;ODPacket update;first.exportToPacketForUpdate(update,&seat);client.updateFromPacket(update);near(client.mLifeLeft,75.875,"ghost update lifetime");near(client.mStateTurns,1.125,"ghost update phase");check(update.cursor==update.tokens.size(),"ghost update tail symmetry");
 }
 GhostEntity oldGhost;oldGhost.map=&map;std::stringstream old("1 old Rat victim 2 3 7 45.125 floating none");check(oldGhost.importFromStream(old)&&oldGhost.mHowlTurns==100,"legacy ghost without optional runtime");GhostEntity bad;bad.map=&map;std::stringstream badGhost("1 bad Rat victim 2 3 7 45.125 invalid none");check(!bad.importFromStream(badGhost),"invalid phase rejected");
 GhostEntity boxed;boxed.map=&map;boxed.seat=&seat;boxed.mName="inside";boxed.mState=GhostState::boxed;boxed.mLifeLeft=31.625;map.ghosts.push_back(&boxed);
 GhostBoxEntity box;box.map=&map;box.seat=&seat;box.mPosition=Ogre::Vector3(4,5,0);box.mOpenTurns=166.5;box.mAssignedHunter="hunter";box.mGhostNames={"inside","missing"};std::stringstream boxSave;box.exportToStream(boxSave);GhostBoxEntity loaded;loaded.map=&map;check(loaded.importFromStream(boxSave),"box complete save");near(loaded.mOpenTurns,166.5,"box fractional opening time");check(loaded.mGhostNames==box.mGhostNames&&loaded.mAssignedHunter=="hunter","box complete identities");
 loaded.doUpkeep();check(!loaded.deleted,"box before 168 turns");near(boxed.mLifeLeft,31.625,"boxed lifetime paused during lying-box countdown");loaded.doUpkeep();check(loaded.deleted&&boxed.mState==GhostState::floating&&boxed.mAssignedHunter.empty()&&boxed.mPosition.x==4,"expired box releases at exact box placement");near(boxed.mLifeLeft,31.625,"release retains catch lifetime");
 ODPacket bp;box.exportToPacket(bp,&seat);GhostBoxEntity bc;bc.map=&map;bc.importFromPacket(bp);check(bp.cursor==bp.tokens.size()&&bc.mGhostNames==box.mGhostNames,"box creation all names");ODPacket bu;box.exportToPacketForUpdate(bu,&seat);bc.updateFromPacket(bu);check(bu.cursor==bu.tokens.size()&&bc.mOpenTurns==166.5,"box update symmetry");
 RoomCrypt crypt;crypt.map=&map;crypt.seat=&seat;crypt.mCorpseLevels={2,19,7};Creature corpse;corpse.name="body";crypt.mRottingCreatures[map.getTile(1,2)]=&corpse;crypt.mRottingCreatures[map.getTile(2,2)]=nullptr;std::stringstream cs;crypt.exportToStream(cs);cs<<" EndRoom";RoomCrypt restored;restored.map=&map;check(restored.importFromStream(cs),"crypt complete tags");std::string token;cs>>token;check(token=="EndRoom"&&restored.mCorpseLevels==crypt.mCorpseLevels&&restored.mCorpseSpotNames[{1,2}]=="body"&&restored.mCorpseSpotNames[{2,2}]=="none","crypt FIFO names and following record");std::stringstream legacy("0 [/Room] [Room] 9 next");RoomCrypt oldCrypt;check(oldCrypt.importFromStream(legacy),"legacy trailing crypt zero");legacy>>token;check(token=="[/Room]","legacy crypt leaves following room intact");
 corpse.mIsCarried=true;corpse.mCorpseCarrierName.clear();std::stringstream forcedCrypt;crypt.exportToStream(forcedCrypt);RoomCrypt forcedCryptLoaded;forcedCryptLoaded.map=&map;check(forcedCryptLoaded.importFromStream(forcedCrypt)&&forcedCryptLoaded.mCorpseSpotNames[{1,2}]=="none","hand-drop body does not retain its grave reservation after load");corpse.mIsCarried=false;
 Creature hunter;hunter.map=&map;hunter.savedPath={Ogre::Vector2(2,3),Ogre::Vector2(3,3)};for(uint32_t state=0;state<=10;++state){CreatureActionHuntGhost action(hunter);action.mState=state;action.mTarget="target";action.mHookRoom="hooks";action.mHookX=2;action.mHookY=3;action.mTurns=1.125;action.mRepathTurns=3.875;action.mHookSlot=7;action.mEquipped=true;action.mGhosts={"a","b","c"};action.mReviveGhosts={"a","c"};action.mReviveTarget="a";action.mEmptyRoom="press";action.mDestination=map.getTile(3,4);action.mEmptyAnchor=map.getTile(4,4);std::stringstream hs;hs<<std::setprecision(17);action.exportToStream(hs);hs>>token;check(token=="[GhostHunt]","hunter opening tag");CreatureActionHuntGhost resumed(hunter);check(resumed.importFromStream(hs),"all eleven hunt states roundtrip (state 10 snaps the box shut, state 9 picks up the closed box)");near(resumed.mTurns,1.125,"hunter fractional step");near(resumed.mRepathTurns,3.875,"hunter fractional repath");check(resumed.mHookSlot==7&&resumed.mGhosts==action.mGhosts&&resumed.mReviveGhosts==action.mReviveGhosts&&resumed.mDestination==action.mDestination&&resumed.mEmptyAnchor==action.mEmptyAnchor&&resumed.mLoadedPath.size()==2,"exact hook cauldron stand path and revival candidates");}
 for(const std::string& malformed:{"11 none none 0 0 0 0 [/GhostHunt]","2 none none 0 0 -1 0 [/GhostHunt]","2 none none 0 0 1 1 [/GhostHunt]"}){CreatureActionHuntGhost action(hunter);std::stringstream stream(malformed);check(!action.importFromStream(stream),"malformed hunt rejected");}
 SeatRecord record;record.mEctoplasmLevels=8.875;record.mGhostProduct=GhostProduct::crystal;record.mGhostRevive=false;record.mGhostBellTargets={"a","b"};std::stringstream ss;record.save(ss);ss<<" EndSeat";SeatRecord rs;check(rs.load(ss)&&rs.mEctoplasmLevels==8.875&&rs.mGhostProduct==GhostProduct::crystal&&!rs.mGhostRevive&&rs.mGhostBellTargets==record.mGhostBellTargets,"seat bar switches and one-shot bells");std::stringstream emptySeat("[Other] [/Other] EndSeat");SeatRecord defaults;check(defaults.load(emptySeat)&&defaults.mEctoplasmLevels==0&&defaults.mGhostProduct==GhostProduct::mana&&defaults.mGhostRevive,"old seat defaults to the mana still");for(const std::string& text:{"[GhostRoom] -1 0 1 [/GhostRoom] EndSeat","[GhostRoom] 1 3 1 [/GhostRoom] EndSeat","[GhostRoom] 1 0 1 wrong EndSeat"}){SeatRecord broken;std::stringstream stream(text);check(!broken.load(stream),"invalid seat settings rejected");}
 CorpseRecord cr;cr.mCorpseTurns=88.125;cr.mDecayTurns=2.875;cr.mIsCarried=true;cr.mCorpseCarrierName="worker";cr.mDeathCounter=std::numeric_limits<unsigned int>::max();std::stringstream cps;cr.save(cps);cps<<" EndCreature";CorpseRecord rr;check(rr.load(cps)&&rr.mCorpseTurns==88.125&&rr.mDecayTurns==2.875&&rr.mDeathCounter==std::numeric_limits<unsigned int>::max()&&rr.mCorpseCarrierName=="worker","corpse exact counters and transient consumed/carrier");std::stringstream pending("CorpseDeathPending=1 [Corpse] 0 -1 [/Corpse] EndCreature");CorpseRecord pendingRecord;check(pendingRecord.load(pending)&&pendingRecord.mDeathCounter==0,"pending death survives arbitrary tag order");std::stringstream oldCorpse("[Other] [/Other] EndCreature");CorpseRecord oldRecord;check(oldRecord.load(oldCorpse)&&oldRecord.mCorpseTurns==0&&oldRecord.mDecayTurns==-1,"old corpse defaults");std::stringstream revival("[GhostRevival] 13.125 80 [/GhostRevival] EndCreature");CorpseRecord rev;check(rev.load(revival)&&rev.mSavedRevivalThirst==80&&rev.mRevivalThirstFromSave&&rev.mGhostRevived,"old special mood is read and dropped, direct thirst continuation");CorpseRecord revivedSave;revivedSave.mGhostRevived=true;revivedSave.mThirst=80;std::stringstream revivalOut;revivedSave.save(revivalOut);check(revivalOut.str().find("[GhostRevival] 0 80 [/GhostRevival]")!=std::string::npos,"the revival block writes 0 as its first value and the thirst second");revivalOut<<" EndCreature";CorpseRecord revivalBack;check(revivalBack.load(revivalOut)&&revivalBack.mSavedRevivalThirst==80&&revivalBack.mGhostRevived,"the written revival block loads again");

 for(const std::string& invalid:{"[Corpse] -0.125 -1 [/Corpse] EndCreature","[Corpse] 1 -1.125 [/Corpse] EndCreature","[Corpse] 1 0 wrong EndCreature","[GhostRevival] 2 100.125 [/GhostRevival] EndCreature"}){CorpseRecord record;std::stringstream stream(invalid);check(!record.load(stream),"malformed corpse and revival optional blocks rejected");}
 for(const std::string& invalid:{"0 CorpseLevels 2 1","0 CryptSpots 1 2 3"}){RoomCrypt record;std::stringstream stream(invalid);check(!record.importFromStream(stream),"short crypt FIFO and spot records rejected");}
 GhostBoxEntity legacyBox;legacyBox.map=&map;std::stringstream oldBox("old 2 3 17.875 0");check(legacyBox.importFromStream(oldBox)&&legacyBox.mAssignedHunter.empty()&&legacyBox.mOpenTurns==17.875,"legacy box without runtime");
 CreatureActionHuntGhost legacyHunt(hunter);std::stringstream oldHunt("2 none none 1 2 1.375 1 inside [/GhostHunt] NEXT");check(legacyHunt.importFromStream(oldHunt)&&legacyHunt.mRestoring&&legacyHunt.mGhosts.size()==1,"old hunter without runtime");oldHunt>>token;check(token=="NEXT","old hunter preserves following tag");
 CreatureActionHuntGhost oldBeam(hunter);std::stringstream oldBeamHunt("3 inside hooks 1 2 4.25 0 [/GhostHunt] NEXT");check(oldBeam.importFromStream(oldBeamHunt)&&oldBeam.mRestoring&&oldBeam.mState==3&&oldBeam.mTarget=="inside","an old save in the beam state still loads");near(oldBeam.mTurns,4.25,"an old beam resumes with its saved clock, so only the remaining beam time runs");
 // Load legacy progress first, then save with the inherited low precision of the save file stream (6 is the stream
 // default, 3 a lower one). Four fixed balances cover a long fraction, a value near one, a tiny fraction and
 // whole-plus-fraction storage; each goes through three save/load cycles (8 cases, 24 round trips).
 const char* legacyBalances[]={"0.12345678901234566","0.99999999999999989","1.2345678901234567e-12","8.1234567890123444"};
 const double expectedBalances[]={0.12345678901234566,0.99999999999999989,1.2345678901234567e-12,8.1234567890123444};
 for(int balance=0;balance<4;++balance)for(int precision:{6,3})
 {
  SeatRecord legacy;std::stringstream oldProgress(std::string("[GhostRoom] ")+legacyBalances[balance]+" 2 0 [/GhostRoom] EndSeat");
  check(legacy.load(oldProgress)&&legacy.mEctoplasmLevels==expectedBalances[balance],"legacy fractional balance loads exactly");
  for(int cycle=0;cycle<3;++cycle)
  {
   std::stringstream saved;saved.precision(precision);legacy.save(saved);
   check(saved.precision()==precision,"the ghost room writer gives back the inherited stream precision");
   saved<<" EndSeat";SeatRecord restored;
   check(restored.load(saved)&&restored.mEctoplasmLevels==expectedBalances[balance],
       "three repeated save/load cycles retain the exact ectoplasm levels");
   check(restored.mGhostProduct==GhostProduct::crystal&&!restored.mGhostRevive,"fractional save keeps chosen apparatus and revive switch");
   legacy=restored;
  }
 }
 SeatRecord reordered;std::stringstream order("[GhostRoom] 1.125 1 0 [/GhostRoom] [GhostBells] 1 earlier [/GhostBells] EndSeat");check(reordered.load(order)&&reordered.mEctoplasmLevels==1.125&&reordered.mGhostBellTargets.count("earlier"),"seat optional blocks also load in reverse order");
 RoomGhostRoom restoredRoom;restoredRoom.type=RoomType::ghostRoom;restoredRoom.seat=&seat;restoredRoom.name="press";map.rooms.push_back(&restoredRoom);hunter.tile=map.getTile(2,2);
 for(uint32_t phase:{2u,3u,10u,6u}){CreatureActionHuntGhost resumed(hunter);resumed.mState=phase;resumed.mRestoring=true;resumed.equipment=&restoredRoom;resumed.mHookSlot=7;resumed.mHookX=1;resumed.mHookY=2;resumed.mTarget="inside";resumed.mEmptyRoom="press";resumed.mDestination=map.getTile(3,4);resumed.mEmptyAnchor=map.getTile(4,4);resumed.mLoadedPath={Ogre::Vector2(3,3)};resumed.restore();check(resumed.mRegistered&&!resumed.mRestoring&&restoredRoom.restoredSlot==7,"load binds exact reserved hook slot before assignment");check(hunter.animation==(phase==2?"Throw":phase==3?"Beam":phase==10?"Idle":"Walk"),"load restores exact active phase pose (2 box throw, 3 beam pull, 10 box snapping shut, 6 still walking to the cauldron puts the trap in only on arrival, decision 865)");if(phase==10)check(resumed.mBeamTarget.empty(),"a loaded snap shows no beam");if(phase==6)check(restoredRoom.standing==resumed.mDestination&&restoredRoom.anchor==resumed.mEmptyAnchor,"load restores exact occupied cauldron and standing place");}
 // Decision 865: a delivery loaded at the cauldron past its put-in (GhostPutInSeconds 2 = 2.8 turns, decision 936) has the trap already in the device and the hunter waits idle; before it the put-in still runs on the next step
 hunter.tile=map.getTile(3,4);for(double turns:{0.5,2.8,7.0}){CreatureActionHuntGhost resumed(hunter);resumed.mState=6;resumed.mRestoring=true;resumed.equipment=&restoredRoom;resumed.mHookSlot=7;resumed.mHookX=1;resumed.mHookY=2;resumed.mEmptyRoom="press";resumed.mGhosts={"inside"};resumed.mTurns=turns;resumed.mDestination=map.getTile(3,4);resumed.mEmptyAnchor=map.getTile(4,4);hunter.animation="none";resumed.restore();check(resumed.isTransferring(),"a loaded hunter standing at his cauldron with a ghost is delivering");check(resumed.mPutIn==(turns>=2.8)&&hunter.animation==(turns>=2.8?"Idle":"none"),"a loaded delivery past its put-in waits idle with the trap in the device, before it the put-in is still to come");check(restoredRoom.standing==resumed.mDestination&&restoredRoom.anchor==resumed.mEmptyAnchor,"a loaded delivery keeps its exact cauldron and standing place");}
 hunter.moving=true;{CreatureActionHuntGhost walking(hunter);walking.mState=6;walking.mRestoring=true;walking.equipment=&restoredRoom;walking.mEmptyRoom="press";walking.mGhosts={"inside"};walking.mTurns=7;walking.mDestination=map.getTile(3,4);walking.mEmptyAnchor=map.getTile(4,4);hunter.animation="none";walking.restore();check(!walking.isTransferring()&&!walking.mPutIn&&hunter.animation=="none","a loaded hunter still moving onto his cauldron tile has not put the trap in yet");}hunter.moving=false;
 // Both pickup states retain each flag independently, the fractional clock and the following record.
 for(uint32_t phase:{8u,9u})for(bool walked:{false,true})for(bool picking:{false,true}){
  CreatureActionHuntGhost action(hunter);action.mState=phase;action.mTurns=1.375;action.mPickUpWalked=walked;action.mPickingUp=picking;
  std::stringstream saved;saved<<std::setprecision(17);action.exportToStream(saved);saved<<" NEXT";saved>>token;
  CreatureActionHuntGhost resumed(hunter);check(token=="[GhostHunt]"&&resumed.importFromStream(saved),"pickup states save and load");saved>>token;
  check(resumed.mState==phase&&resumed.mPickUpWalked==walked&&resumed.mPickingUp==picking&&token=="NEXT","pickup flags and following record roundtrip");near(resumed.mTurns,1.375,"pickup fractional clock roundtrip");
 }
 // The original runtime block predates pickup flags; both pickup states must still load it.
 for(uint32_t phase:{8u,9u}){
  std::stringstream legacy;legacy<<phase<<" inside hooks 1 2 1.375 0 [/GhostHunt] [GhostHuntRuntime] 1 3.875 7 0 none none -1 -1 -1 -1 0 [/GhostHuntRuntime] NEXT";
  CreatureActionHuntGhost resumed(hunter);check(resumed.importFromStream(legacy)&&!resumed.mPickUpWalked&&!resumed.mPickingUp,"pre-pickup runtime defaults");legacy>>token;check(token=="NEXT","pre-pickup runtime preserves next record");near(resumed.mTurns,1.375,"pre-pickup runtime keeps saved clock");
 }
 for(const std::string& tail:{"pickup","pickup 1","pickup 1 1 wrong","pickup 2 1 [/GhostHuntRuntime]"}){
  std::stringstream broken;broken<<"9 inside hooks 1 2 1.375 0 [/GhostHunt] [GhostHuntRuntime] 1 3.875 7 0 none none -1 -1 -1 -1 0 "<<tail;
  CreatureActionHuntGhost resumed(hunter);check(!resumed.importFromStream(broken),"truncated invalid or unclosed pickup record rejected");
 }
 // A resumed bend faces the target horizontally and binds the current tick without restarting its clock.
 boxed.mPosition=Ogre::Vector3(5,6,2);box.mName="lying";box.mPosition=Ogre::Vector3(6,5,0);map.pickupBox=&box;map.turn=47;hunter.tile=map.getTile(2,2);
 for(uint32_t phase:{8u,9u})for(bool found:{false,true}){
  CreatureActionHuntGhost resumed(hunter);resumed.mState=phase;resumed.mRestoring=true;resumed.equipment=&restoredRoom;resumed.mTarget=found?(phase==9?"inside":"lying"):"missing";resumed.mPickingUp=true;resumed.mTurns=1.375;hunter.animation="none";
  resumed.restore();check(resumed.mRegistered&&!resumed.mRestoring&&resumed.mPickUpWalked&&resumed.mPickingUp,"restored pickup stays active and already approached");
  check(resumed.mLastTimedTurn==47&&hunter.animation=="Idle"&&hunter.restoredLoop&&!hunter.restoredReset,"restored pickup binds current turn and keeps idle pose continuation");near(resumed.mTurns,1.375,"restored pickup preserves elapsed fractional time");
  // State 8 resolves the dropped box; state 9 resolves the elevated boxed ghost through GameEntity.
  near(hunter.restoredFacing.x,found?(phase==9?3:4):0,"restored pickup target facing X or missing-target zero");near(hunter.restoredFacing.y,found?(phase==9?4:3):0,"restored pickup target facing Y or missing-target zero");near(hunter.restoredFacing.z,0,"restored pickup never tilts hunter");
 }
 for(uint32_t phase:{8u,9u})for(bool hasPath:{false,true}){
  CreatureActionHuntGhost resumed(hunter);resumed.mState=phase;resumed.mRestoring=true;resumed.equipment=&restoredRoom;resumed.mPickUpWalked=true;resumed.mTurns=.625;hunter.animation="none";hunter.savedPath.clear();
  if(hasPath)resumed.mLoadedPath={Ogre::Vector2(3.25f,4.5f)};
  resumed.restore();check(!resumed.mPickingUp&&resumed.mPickUpWalked==hasPath&&resumed.mLastTimedTurn==-1,"approaching pickup keeps its path or repeats approach without path");
  check(hunter.animation==(hasPath?"Walk":"none")&&hunter.savedPath.size()==(hasPath?1u:0u),"approaching pickup restores walk without starting bend");
  if(hasPath){near(hunter.savedPath.front().x,3.25,"pickup approach exact path X");near(hunter.savedPath.front().y,4.5,"pickup approach exact path Y");}
 }
 for(uint32_t phase:{0u,2u,3u,4u,10u}){CreatureActionHuntGhost resumed(hunter);resumed.mState=phase;resumed.mRestoring=true;resumed.equipment=&restoredRoom;resumed.mPickingUp=true;resumed.mPickUpWalked=true;resumed.restore();check(!resumed.mPickingUp&&!resumed.mPickUpWalked,"other hunt phases clear stale pickup flags");}
 std::cout<<"ghost streams and packets: ok\n";
}
'''
    run_probe('ghost-streams',code)


# Assemble the original creature/room presentation tails and free-reveal codecs.
def packet_fixture():
    from check_ghost_rules import PRELUDE
    status = read('source/rooms/RoomManagerStatus.h').replace('#include "rooms/RoomType.h"', '')
    status_prelude = PRELUDE.replace('enum class RoomType{crypt,ghostRoom,other};',
        'enum class RoomType{crypt,ghostRoom,other,merchant,tavern,spa,infirmary,alchemyLab,casino,workshop,portal};')
    code = status_prelude + status + read('source/game/WorkerJobs.h') + r'''
//! \brief Supplies transparent unchanged base packet and stream prefixes.
struct RenderedMovableEntity{
 //! \brief Supplies ordinary creation prefix.
 void exportToPacket(ODPacket&,const Seat*)const{}
 //! \brief Supplies ordinary creation reader prefix.
 void importFromPacket(ODPacket&){}
 //! \brief Supplies ordinary update prefix.
 void exportToPacketForUpdate(ODPacket&,Seat*){}
 //! \brief Supplies ordinary update reader prefix.
 void updateFromPacket(ODPacket&){}
};
//! \brief Retains actual furniture presentation state and merchant fields.
struct BuildingObject:RenderedMovableEntity{Ogre::Vector2 mFurnitureScale{.75f,1.25f};int32_t mItemBagQuality=2;bool mItemBagSealed=true;double mGhostFill=.625,mGhostAlarm=3.125;
 //! \brief Runs original furniture creation writer.
 void exportToPacket(ODPacket&,const Seat*)const;
 //! \brief Runs original furniture creation reader.
 void importFromPacket(ODPacket&);
 //! \brief Runs original furniture update writer.
 void exportToPacketForUpdate(ODPacket&,Seat*);
 //! \brief Runs original furniture update reader.
 void updateFromPacket(ODPacket&);
};
//! \brief Supplies unchanged ordinary-spell codec services to the free reveal extension.
struct Spell:RenderedMovableEntity{
 //! \brief Supplies ordinary spell stream prefix.
 void exportToStream(std::ostream&)const{}
 //! \brief Supplies ordinary spell stream reader prefix.
 bool importFromStream(std::istream&){return true;}
};
//! \brief Stores the actual reveal mode, base radius and remaining lifetime.
struct SpellEyeEvil:Spell{bool mFreeMode=false;uint32_t mFreeRadius=0;int32_t mFreeTurns=0;int duration=0;
 //! \brief Receives the exact restored free-spell duration.
 void setDuration(int value){duration=value;}
 //! \brief Runs original free-mode save writer.
 void exportToStream(std::ostream&)const;
 //! \brief Runs original free-mode save reader.
 bool importFromStream(std::istream&);
 //! \brief Runs original free-mode creation writer.
 void exportToPacket(ODPacket&,const Seat*)const;
 //! \brief Runs original free-mode creation reader.
 void importFromPacket(ODPacket&);
};
'''
    building = read('source/entities/BuildingObject.cpp')
    for sig in ['void BuildingObject::exportToPacket(', 'void BuildingObject::importFromPacket(',
            'void BuildingObject::exportToPacketForUpdate(', 'void BuildingObject::updateFromPacket(']:
        code += function(building,sig)
    eye = read('source/spells/SpellEyeEvil.cpp')
    for sig in ['void SpellEyeEvil::exportToStream(', 'bool SpellEyeEvil::importFromStream(',
            'void SpellEyeEvil::exportToPacket(', 'void SpellEyeEvil::importFromPacket(']:
        code += function(eye,sig)
    source = read('source/entities/Creature.cpp')
    writer = function(source,'void Creature::exportToPacket(')
    update = function(source,'void Creature::exportToPacketForUpdate(')
    reader = function(source,'void Creature::importFromPacket(')
    update_reader = function(source,'void Creature::updateFromPacket(')
    full_tail = writer[writer.index('    exportSkillBuildToPacket(os);'):writer.rindex('}')]
    update_tail = update[update.index('    exportSkillBuildToPacket(os);'):update.rindex('}')]
    read_start = reader.index('    importSkillBuildFromPacket(is);')
    read_end = reader.index('    setupDefinition(',read_start)
    full_read = reader[read_start:read_end]
    update_start = update_reader.index('    importSkillBuildFromPacket(is);')
    update_end = update_reader.index('    // The thief sack',update_start)
    update_read = update_reader[update_start:update_end]
    code += r'''
//! \brief Supplies the running mood effect record the real packet writer and reader name.
struct CreatureMoodEffect{std::string mName;double mStrength=0,mTurnsLeft=0;
 //! \brief Creates an empty effect.
 CreatureMoodEffect(){}
 //! \brief Creates an effect with its three saved values.
 CreatureMoodEffect(const std::string& name,double strength,double turnsLeft):mName(name),mStrength(strength),mTurnsLeft(turnsLeft){}};
const uint32_t MOOD_SAVE_MAX_ITEMS=1000;
//! \brief Retains every field in the real existing item/needs/thirst/mood effects/corpse/hunter/drag packet tail.
struct CreatureTail{std::vector<CreatureMoodEffect> mMoodEffects={CreatureMoodEffect("MakeUnhappy",-1.5,200.25),CreatureMoodEffect("Rested",2.5,12)};Seat* owner=nullptr;double mGoldCarried=12.25,mGoldStolen=4.5,mInfirmaryMood=7.5,mUrge=9.125,mCreatureDirt=2.75,mThirst=80,mTavernMood=-2.5,mDrunk=4.125,mHangoverTurns=3.375,mSpaMood=5.5,mRelaxTurns=6.25,mCorpseTurns=167.875,mDecayTurns=22.125,mGhostThrowTurns=.375,mGhostThrowClientTurns=0;bool mGhostBackpack=true;std::string mGhostBeamTarget="ghost",mGhostThrowTarget="target";uint32_t mGhostBoxMode=2;int skill=3,items=4;
 std::string mDragWorkerName;
 //! \brief Returns owner for exact existing visibility masks.
 Seat* getSeat()const{return owner;}
 //! \brief Keeps the stolen part between 0 and the purse, as the real creature does.
 void clampGoldStolen(){if(mGoldStolen>mGoldCarried)mGoldStolen=mGoldCarried;if(mGoldStolen<0)mGoldStolen=0;}
 //! \brief Supplies distinct unchanged skill-prefix tokens.
 void exportSkillBuildToPacket(ODPacket& os)const{os<<skill;}
 //! \brief Reads unchanged skill-prefix tokens.
 void importSkillBuildFromPacket(ODPacket& is){OD_ASSERT_TRUE(is>>skill);}
 //! \brief Supplies distinct unchanged item-prefix tokens.
 void exportItemsToPacket(ODPacket& os,const Seat*)const{os<<items;}
 //! \brief Reads unchanged item-prefix tokens.
 bool importItemsFromPacket(ODPacket& is){return bool(is>>items);}
 //! \brief Runs the real four-field thirst writer.
 void exportThirstStateToPacket(ODPacket&)const;
 //! \brief Runs the real four-field thirst reader.
 void importThirstStateFromPacket(ODPacket&);
 //! \brief Runs the real two-field lava spa writer.
 void exportSpaStateToPacket(ODPacket&)const;
 //! \brief Runs the real two-field lava spa reader.
 void importSpaStateFromPacket(ODPacket&);
 //! \brief Runs the real running mood effects writer (a count, then name, strength and turns left; the count is 0 for other seats).
 void exportMoodEffectsToPacket(ODPacket&,const Seat*)const;
 //! \brief Runs the real running mood effects reader.
 void importMoodEffectsFromPacket(ODPacket&);
 //! \brief Runs the unchanged complete creation tail.
 void full(ODPacket& os,const Seat* seat)const{FULL_WRITE}
 //! \brief Runs the unchanged complete update tail including owner masks.
 void update(ODPacket& os,Seat* seat){UPDATE_WRITE}
 //! \brief Runs the unchanged complete creation decoder tail.
 void readFull(ODPacket& is){FULL_READ}
 //! \brief Runs the unchanged complete update decoder tail.
 void readUpdate(ODPacket& is){UPDATE_READ}
};
'''.replace('FULL_WRITE',full_tail).replace('UPDATE_WRITE',update_tail).replace('FULL_READ',full_read).replace('UPDATE_READ',update_read)
    code += function(source,'void Creature::exportThirstStateToPacket(').replace('Creature::','CreatureTail::')
    code += function(source,'void Creature::importThirstStateFromPacket(').replace('Creature::','CreatureTail::')
    code += function(source,'void Creature::exportSpaStateToPacket(').replace('Creature::','CreatureTail::')
    code += function(source,'void Creature::importSpaStateFromPacket(').replace('Creature::','CreatureTail::')
    code += function(source,'void Creature::exportMoodEffectsToPacket(').replace('Creature::','CreatureTail::')
    code += function(source,'void Creature::importMoodEffectsFromPacket(').replace('Creature::','CreatureTail::')
    seat_source = read('source/game/SeatData.cpp')
    seat_writer = function(seat_source,'void SeatData::exportToPacketForUpdate(')
    seat_writer = seat_writer[seat_writer.index('    os << getInfirmaryPayer()'):seat_writer.rindex('}')]
    seat_reader = function(seat_source,'bool SeatData::importFromPacketForUpdate(')
    seat_reader = seat_reader[seat_reader.index('    int32_t payer = 0;'):seat_reader.rindex('}')]
    read_jobs = function(seat_source, 'bool SeatData::readWorkerJobSettings(').replace('SeatData::', '')
    write_jobs = function(seat_source, 'void SeatData::writeWorkerJobSettings(').replace('SeatData::', '')
    code += r'''
//! \brief Keeps the actual owner-only room setting codec tail and its old infirmary prefix.
struct CombatGroupsView{};
struct SeatDataTail{std::array<RoomManagerEntry,9> mRoomManagerEntries=emptyRoomManagerEntries();CombatGroupsView mCombatGroupsView;
 int mNumCreaturesPortal=3;std::vector<uint32_t> mPortalPlaces{6,7};
 //! \brief Stands in for the group view of the combat groups, which has its own check (check_combat_groups.py).
 static void writeCombatGroupsView(ODPacket&,const CombatGroupsView&){}
 //! \brief Stands in for the group view reader of the combat groups.
 static bool readCombatGroupsView(ODPacket&,CombatGroupsView&){return true;}
 //! \brief The bound of the portal list of the seat update, as in SeatData.cpp.
 static const uint32_t MAX_PORTALS_IN_UPDATE=1000;
int32_t payer=1,mInfirmaryThreshold=65;bool mInfirmaryHealOn=false,mGhostRevive=false;double mEctoplasmLevels=8.875;GhostProduct mGhostProduct=GhostProduct::crystal;
 WorkerJobSettings mWorkerJobSettings{{},0,{{0,1,2,3,4,5}},{{0,1,2,3,4,5,6}},0};uint32_t mFreeWorkers=0;std::array<uint32_t,6> mWorkerJobCounts{};
 READ_JOBS
 WRITE_JOBS
 //! \brief Returns the existing payer setting.
 int32_t getInfirmaryPayer()const{return payer;}
 //! \brief Receives the existing payer setting.
 void setInfirmaryPayer(int32_t value){payer=value;}
 //! \brief Receives the existing threshold setting.
 void setInfirmaryThreshold(int32_t value){mInfirmaryThreshold=value;}
 //! \brief Receives the existing healing switch.
 void setInfirmaryHealOn(bool value){mInfirmaryHealOn=value;}
 //! \brief Executes the original owner-only settings writer.
 void save(ODPacket& os)const{SEAT_WRITE}
 //! \brief Executes the original owner-only settings decoder and validation.
 bool load(ODPacket& is){SEAT_READ}
};
'''.replace('SEAT_WRITE',seat_writer).replace('SEAT_READ',seat_reader).replace('READ_JOBS','static ' + read_jobs).replace('WRITE_JOBS','static ' + write_jobs)
    return code

# Check tail symmetry and preserved old fields as well as free reveal legacy boundaries.
def packet_checks():
    protocol = read('source/network/ODPacket.h')
    client = read('source/network/ODClient.cpp')
    server = read('source/network/ODServer.cpp')
    assert 'WIRE_SCHEMA_SUFFIX' in protocol
    assert 'NetworkProtocol::WIRE_SCHEMA_SUFFIX' in client and 'NetworkProtocol::WIRE_SCHEMA_SUFFIX' in server
    hello = server.index('NetworkProtocol::WIRE_SCHEMA_SUFFIX')
    assert hello < server.index('ServerNotificationType::loadLevel',hello), 'schema rejects before changed records'
    code = packet_fixture()+r'''
//! \brief Checks exact real packet tails and old ordinary-spell continuations.
int main(){
 Seat owner,other;CreatureTail first;first.owner=&owner;first.mDragWorkerName="drag-worker";for(bool update:{false,true})for(Seat* viewer:{&owner,&other}){ODPacket packet;if(update)first.update(packet,viewer);else first.full(packet,viewer);CreatureTail second;if(update)second.readUpdate(packet);else second.readFull(packet);check(packet.cursor==packet.tokens.size(),"complete creature tail symmetry");near(second.mGoldCarried,12.25,"gold remains double");near(second.mGoldStolen,4.5,"stolen gold precedes the drag worker field");check(second.mDragWorkerName=="drag-worker","live drag worker identity roundtrips for every viewer and packet kind");check(second.skill==3&&second.items==4,"old skill and item tails retained");near(second.mCorpseTurns,167.875,"corpse counter public exact");near(second.mDecayTurns,22.125,"decay counter public exact");check(second.mGhostBackpack&&second.mGhostBeamTarget=="ghost"&&second.mGhostBoxMode==2&&second.mGhostThrowTarget=="target","all hunter visual fields");near(second.mGhostThrowClientTurns,.375,"loaded throw phase exact");bool own=viewer==&owner;near(second.mInfirmaryMood,own?7.5:0,"existing infirmary owner mask");near(second.mUrge,update&&!own?0:9.125,"existing needs update mask");near(second.mThirst,update&&!own?0:80,"existing thirst update mask");near(second.mSpaMood,own?5.5:0,"lava spa owner mask");near(second.mHangoverTurns,update&&!own?0:3.375,"four thirst and two spa fields precede corpse doubles");near(second.mRelaxTurns,own?6.25:0,"relaxation owner mask");check(second.mMoodEffects.size()==(own?2u:0u),"running mood effects only for the own seat, an empty list for other seats clears the reader");if(own)check(second.mMoodEffects[0].mName=="MakeUnhappy"&&second.mMoodEffects[0].mStrength==-1.5&&second.mMoodEffects[0].mTurnsLeft==200.25&&second.mMoodEffects[1].mName=="Rested"&&second.mMoodEffects[1].mStrength==2.5&&second.mMoodEffects[1].mTurnsLeft==12,"running mood effects keep name, strength and turns left");}
 BuildingObject firstObject,secondObject;ODPacket creation;firstObject.exportToPacket(creation,&owner);secondObject.importFromPacket(creation);check(creation.cursor==creation.tokens.size()&&secondObject.mFurnitureScale.x==.75f&&secondObject.mFurnitureScale.y==1.25f&&secondObject.mItemBagQuality==2&&secondObject.mItemBagSealed,"furniture old footprint and item fields preserved");near(secondObject.mGhostFill,.625,"furniture full fill");near(secondObject.mGhostAlarm,3.125,"furniture full alarm");firstObject.mGhostFill=.875;ODPacket update;firstObject.exportToPacketForUpdate(update,&owner);secondObject.updateFromPacket(update);check(update.cursor==update.tokens.size(),"furniture update symmetry");near(secondObject.mGhostFill,.875,"furniture update fill");
 SpellEyeEvil freeEye;freeEye.mFreeMode=true;freeEye.mFreeRadius=3;freeEye.mFreeTurns=7;std::stringstream stream;freeEye.exportToStream(stream);stream<<" EndSpell";SpellEyeEvil restored;check(restored.importFromStream(stream)&&restored.mFreeMode&&restored.mFreeRadius==3&&restored.mFreeTurns==7&&restored.duration==7,"free eye exact saved radius and remaining duration");std::string next;stream>>next;check(next=="EndSpell","free eye leaves following record");std::stringstream old("NextSpell");SpellEyeEvil ordinary;check(ordinary.importFromStream(old)&&!ordinary.mFreeMode,"old ordinary eye no free-mode research leak");old>>next;check(next=="NextSpell","old ordinary eye preserves next record");ODPacket eye;freeEye.exportToPacket(eye,&owner);SpellEyeEvil eyeClient;eyeClient.importFromPacket(eye);check(eye.cursor==eye.tokens.size()&&eyeClient.mFreeRadius==3&&eyeClient.duration==7,"free eye packet symmetry");
 SeatDataTail seatSource,seatResult;seatSource.mRoomManagerEntries[4].count=2;seatSource.mRoomManagerEntries[4].dot=RoomManagerDot::red;ODPacket seatPacket;seatSource.save(seatPacket);check(seatResult.load(seatPacket)&&seatPacket.cursor==seatPacket.tokens.size(),"owner-only seat settings symmetry");near(seatResult.mEctoplasmLevels,8.875,"owner seat bar exact");check(seatResult.mRoomManagerEntries[4].count==2&&seatResult.mRoomManagerEntries[4].dot==RoomManagerDot::red,"room status owner snapshot roundtrip");check(seatResult.mNumCreaturesPortal==3&&seatResult.mPortalPlaces==std::vector<uint32_t>{6,7},"portal overview of the room manager roundtrip");check(seatResult.mGhostProduct==GhostProduct::crystal&&!seatResult.mGhostRevive&&seatResult.payer==1&&seatResult.mInfirmaryThreshold==65&&!seatResult.mInfirmaryHealOn,"old infirmary and new ghost seat fields retained");
 // A partial or invalid room status array must leave the previous complete owner snapshot intact.
 for(uint32_t invalidDot:{4u,99u}){SeatDataTail bad;bad.mRoomManagerEntries[0].count=9;bad.mRoomManagerEntries[7].dot=static_cast<RoomManagerDot>(invalidDot);ODPacket invalid;bad.save(invalid);SeatDataTail result;check(!result.load(invalid)&&result.mRoomManagerEntries[0].count==0,"invalid dot does not partly adopt room snapshot");}
 {SeatDataTail bad;bad.mRoomManagerEntries[1].dot=RoomManagerDot::green;ODPacket invalid;bad.save(invalid);SeatDataTail result;check(!result.load(invalid),"merchant rejects a dot");}
 {SeatDataTail bad;bad.mRoomManagerEntries[8].dot=RoomManagerDot::green;ODPacket invalid;bad.save(invalid);SeatDataTail result;check(!result.load(invalid),"the portals reject a dot");}
 {SeatDataTail bad;bad.mRoomManagerEntries[4].dot=RoomManagerDot::yellow;ODPacket invalid;bad.save(invalid);SeatDataTail result;check(!result.load(invalid),"yellow infirmary dot rejected");}
 {SeatDataTail bad;ODPacket truncated;bad.save(truncated);truncated.tokens.pop_back();SeatDataTail result;check(!result.load(truncated)&&result.mRoomManagerEntries[4].count==0,"truncated room snapshot rejected atomically");}
 for(uint32_t product:{3u,99u}){ODPacket invalid;invalid<<int32_t(1)<<int32_t(65)<<false<<1.25<<product<<true;SeatDataTail result;check(!result.load(invalid)&&result.mEctoplasmLevels==8.875,"invalid product cannot partially adopt ghost settings");}
 std::cout<<"creature furniture and free-eye tails: ok\n";
}
'''
    run_probe('ghost-packet-tails',code)

if __name__ == '__main__':
    main()
    packet_checks()
