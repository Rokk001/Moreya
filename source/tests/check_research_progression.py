"""Compile the actual research rules, Seat methods and packet/save paths.

Run in the maintained Windows developer environment; no game is launched.
World/UI services are fixtures; research methods and wire codec are production code.

The probe reads config/skills.cfg as the game does: joined with its own rows of the content package core-config
(scripts/content_packages.py), written to the probe folder. Without the content the probe is compiled but not run on
the table (its values are own rows) and the run is named as not checked.
"""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "scripts"))
import content_packages  # noqa: E402

prefix = Path(os.environ["CMAKE_PREFIX_PATH"])


def function(text, signature):
    start = text.index(signature)
    opening = text.index("{", start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


seat = (root / "source/game/Seat.cpp").read_text(encoding="utf-8")
manager = (root / "source/game/SkillManager.cpp").read_text(encoding="utf-8")
skill = (root / "source/game/Skill.cpp").read_text(encoding="utf-8")
client = (root / "source/network/ODClient.cpp").read_text(encoding="utf-8")
server = (root / "source/network/ODServer.cpp").read_text(encoding="utf-8")
BRIEF = chr(92) + "brief"
tab_prefix = manager[manager.index("//! " + BRIEF + " Path prefix of the research buttons of the Rooms tab"):
                     manager.index("//! " + BRIEF + " Titles of the tabs")]
no_parents = "static const std::vector<SkillType> NO_PARENTS;"
assert no_parents in manager
seat_levels = seat[seat.index("//! " + BRIEF + " Highest research level of a skill"):seat.index("const std::string Seat::PLAYER_TYPE_HUMAN")]
definitions = tab_prefix + "\n" + no_parents + "\n" + function(manager, "SkillTab getTabOfPrefix(") + "\n" + seat_levels + "\n"
definitions += skill[skill.index("Skill::Skill("):]
# The research level cap of a campaign level (CampaignLevelRules) is part of the research gate
level_rules = (root / "source/game/CampaignLevelRules.cpp").read_text(encoding="utf-8")
definitions += "\n" + level_rules[level_rules.index("namespace CampaignLevelRules"):] + "\n"
definitions += "\n" + "\n".join(function(manager, signature) for signature in [
    "static Skill* createSkill(", "static void registerSkillDef(",
    "SkillManager::SkillManager()", "const Skill* SkillManager::getSkill(",
    "SkillTab SkillManager::getSkillTab(", "void SkillManager::listTabSkills(",
    "bool SkillManager::isAllSkillsDoneForSeat(",
    "double SkillManager::getResearchValue(const Seat*", "double SkillManager::getResearchValue(SkillType",
    "void SkillManager::buildRandomPendingSkillsForSeat("])
definitions += "\n" + "\n".join(function(seat, signature) for signature in [
    "bool Seat::addSkill(", "bool Seat::isSkillDone(", "uint32_t Seat::getSkillLevel(", "uint32_t Seat::getResearchLevelMax(",
    "void Seat::setResearchLevels(", "void Seat::completeResearch(", "void Seat::addSkillPoints(",
    "void Seat::setNextSkill(", "void Seat::setSkillsDone(", "void Seat::setSkillTree(",
    "bool Seat::isSkillNotAllowed(", "bool Seat::isSkillNotFree(", "int32_t Seat::getSkillCost(",
    "uint32_t Seat::getQueuedSkillLevel(",
    "std::vector<std::pair<SkillType, int> > Seat::getQueuedLevels(", "const char* Seat::getResearchGateFailure(",
    "bool Seat::canResearchLevel(", "void Seat::addFreeLevelOneSkills("])
load = seat[seat.index("    uint32_t nbSkill =", seat.index("bool Seat::importSeatFromStream")):
            seat.index("    // Note: At this point, we are reading seats")]
save_start = seat.index('    os << "[SkillDone]"')
save = seat[save_start:seat.index("    // In editor mode, we don't save tile states", save_start)]
decode = function(client, "case ServerNotificationType::skillsDone:")
decode = decode[decode.index("{") + 1:-1].replace("            break;", "            return true;")
request = function(server, "case ClientNotificationType::askSetSkillTree:")
request = request[request.index("{") + 1:-1].replace("            break;", "            return true;")

probe = r'''
#include "game/Skill.h"
#include "game/WorkerJobs.h"
#include "game/SkillType.h"
#include "game/CampaignLevelRules.h"
#include "rooms/RoomType.h"
#include "traps/TrapType.h"
#include "spells/SpellType.h"
#include "network/ODPacket.h"
#include "utils/NameAliases.h"
#include "utils/Translation.h"
//! \brief Stand-in of the language texts: the probe does not look at the research names, so a text is its key.
std::string Translation::tr(const std::string& key) { return key; }
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#define OD_LOG_INF(x) ((void)0)
#define OD_LOG_ERR(x) ((void)0)
#define OD_LOG_WRN(x) ((void)0)
#define OD_ASSERT_TRUE(x) do {if(!(x)) return false;} while(0)
namespace Random {template<typename RandomIt> void shuffle(RandomIt first,RandomIt last){static std::mt19937 generator(1);std::shuffle(first,last,generator);}
 unsigned int Uint(unsigned int low,unsigned int high){static std::mt19937 generator(1);return std::uniform_int_distribution<unsigned int>(low,high)(generator);}}
namespace Helper {std::string toString(int value){return std::to_string(value);} template<class T> std::string toString(T value){std::ostringstream s;s<<value;return s.str();}}
//! \brief Supplies actual research config and the optional merchant parser bound.
class ConfigManager {
public:
    std::map<std::string,int> points;
    std::set<std::string> freeLevelOne;
    enum class ResearchEffectMode {mul,add,dev};
    struct ResearchEffectLine {ResearchEffectMode mMode=ResearchEffectMode::mul;double mValues[3]={1.0,1.0,1.0};};
    static const uint32_t RESEARCH_LEVELS = 3;
    std::map<std::string,ResearchEffectLine> effects;
    static ConfigManager& getSingleton(){static ConfigManager c;return c;}
    //! \brief Supplies the existing merchant margin bound used by optional seat parsing.
    int getRoomConfigInt32(const std::string&) const {return 50;}
    //! \brief Supplies the shipped level-two research cost factor.
    double getResearchCostFactorLevel2() const {return 2.0;}
    //! \brief Supplies the shipped level-three research cost factor.
    double getResearchCostFactorLevel3() const {return 4.0;}
    //! \brief Supplies the shipped level-two research tab share.
    double getResearchLevel2TabShare() const {return 0.5;}
    //! \brief Supplies the shipped level-three research tab share.
    double getResearchLevel3TabShare() const {return 1.0;}
    int getSkillPoints(const std::string& key) const {return points.at(key);}
    bool isSkillFreeLevelOne(const std::string& key) const {return freeLevelOne.count(key)>0;}
    const ResearchEffectLine* getResearchEffect(const std::string& skill,const std::string& effect) const {
        std::map<std::string,ResearchEffectLine>::const_iterator it=effects.find(skill+" "+effect);return it==effects.end()?nullptr:&it->second;}
};
enum class SkillFamily {rooms,traps,spells,keeper,nb};
enum class SkillTab {rooms,traps,spells,nb};
SkillTab getTabOfPrefix(const std::string& skillFamily);
struct SkillDef {
    const Skill* mSkill;const uint32_t mTier;const SkillTab mTab;
    SkillDef(const std::string& family,const Skill* s,uint32_t tier):mSkill(s),mTier(tier),mTab(getTabOfPrefix(family)){}
    void mapSkill(std::vector<std::vector<SkillType>>&){ }
};
struct SkillDefRoom:SkillDef {SkillDefRoom(const std::string& f,const char*,const Skill* s,uint32_t t,RoomType):SkillDef(f,s,t){}};
struct SkillDefTrap:SkillDef {SkillDefTrap(const std::string& f,const char*,const Skill* s,uint32_t t,TrapType):SkillDef(f,s,t){}};
struct SkillDefSpell:SkillDef {SkillDefSpell(const std::string& f,const char*,const Skill* s,uint32_t t,SpellType):SkillDef(f,s,t){}};
struct SkillDefKeeper:SkillDef {SkillDefKeeper(const std::string& f,const char*,const Skill* s,uint32_t t):SkillDef(f,s,t){}};
//! \brief Supplies research-only nodes to the production constructor without a cast action.
struct SkillDefPlain:SkillDef {
    //! \brief Supplies the same tier and tab registration as the production research-only definition.
    SkillDefPlain(const std::string& f,const char*,const Skill* s,uint32_t t):SkillDef(f,s,t){}
};
struct Seat;
struct SkillManager {
    std::vector<const SkillDef*> mSkills;
    std::vector<std::vector<SkillType>> mTabSkills;
    std::vector<std::vector<SkillType>> mSkillsFamily;
    SkillManager();
    static const Skill* getSkill(SkillType);
    static SkillTab getSkillTab(SkillType);
    static void listTabSkills(SkillTab,std::vector<SkillType>&);
    static bool isAllSkillsDoneForSeat(const Seat*);
    static double getResearchValue(SkillType,uint32_t,double,const std::string&);
    static double getResearchValue(const Seat*,SkillType,double,const std::string&);
    static void buildRandomPendingSkillsForSeat(std::vector<SkillType>&,const Seat*);
};
SkillManager& getSkillManager(){static SkillManager m;return m;}
#include "ai/AiSaveFormat.h"
//! \brief Fixture spell name table for the saved spell cooldown block.
struct SpellManager {static const std::string& getSpellNameFromSpellType(SpellType){static std::string n="x";return n;}static SpellType getSpellTypeFromSpellName(const std::string&){return SpellType::nullSpellType;}};
struct Player;
namespace SoundRelativeKeeperStatements {const std::string NewRoom="Keeper/NewRoom";const std::string NewSpell="Keeper/NewSpell";
 const std::string NewTrap="Keeper/NewTrap";}
struct GameMap {bool server=true;uint32_t researchLevelCap=0;bool isServerGameMap()const{return server;}bool isInEditorMode()const{return false;}
 uint32_t getResearchLevelCap()const{return researchLevelCap;}
 std::vector<std::string> keeperLines;void fireKeeperLine(Player*,const std::string& family){keeperLines.push_back(family);}};
struct Player {
    Seat* seat=nullptr;int warnings=0;
    Seat* getSeat()const{return seat;}
    bool getIsHuman()const{return true;}
    bool getHasLost()const{return false;}
    void notifyNoSkillInQueue(){++warnings;}
    uint32_t getSpellCooldownTurns(SpellType)const{return 0;}
    //! \brief No hand cooldown runs in these cases, so the extracted save writes no HandCooldown block.
    double getHandCooldownSeconds()const{return 0.0;}
};
enum class ServerNotificationType {skillsDone,skillTree,chatServer};
enum class EventShortNoticeType {aboutSkills};
ODPacket& operator<<(ODPacket& packet,EventShortNoticeType type){return packet<<static_cast<int>(type);}
struct ServerNotification {
    ServerNotificationType type; ODPacket mPacket;
    ServerNotification(ServerNotificationType t,Player*):type(t){}
};
struct ODServer {
    std::vector<std::unique_ptr<ServerNotification>> sent;
    static ODServer& getSingleton(){static ODServer s;return s;}
    void queueServerNotification(ServerNotification* n){sent.emplace_back(n);}
};
GIFTBOXENUM
PLEASUREROOMENUMS
enum class GhostProduct : uint32_t { research = 0, mana = 1, crystal = 2 };
//! \brief Supplies the tile position the extracted save of the running reveals writes.
struct Tile { int x=0,y=0; int getX()const{return x;} int getY()const{return y;} };
//! \brief Supplies seat storage for actual research and optional shared-room save methods.
struct Seat {
    //! \brief The running reveals the extracted save and load handle (none in these cases).
    std::vector<std::pair<Tile*, uint32_t> > mRevealedTiles;
    std::vector<std::pair<std::pair<int, int>, uint32_t> > mRevealedTilesLoaded;
    GameMap world;GameMap* mGameMap=&world;Player player;
    TavernPayer mTavernPayer=TavernPayer::keeper;SpaPayer mSpaPayer=SpaPayer::keeper;
    CasinoPayout mCasinoPayout=CasinoPayout::smiles;
    //! \brief Supplies the human keeper's shared tavern payer to the extracted save path.
    TavernPayer getTavernPayer()const{return mTavernPayer;}
    //! \brief Stores the shared tavern payer parsed by the production seat loader.
    void setTavernPayer(TavernPayer payer){mTavernPayer=payer;}
    //! \brief Supplies the human keeper's shared spa payer to the extracted save path.
    SpaPayer getSpaPayer()const{return mSpaPayer;}
    //! \brief Stores the shared spa payer parsed by the production seat loader.
    void setSpaPayer(SpaPayer payer){mSpaPayer=payer;}
    //! \brief Supplies the shared casino payout to the extracted save path.
    CasinoPayout getCasinoPayout()const{return mCasinoPayout;}
    //! \brief Stores the shared casino payout parsed by the production seat loader.
    void setCasinoPayout(CasinoPayout payout){mCasinoPayout=payout;}
    WorkerJobSettings mWorkerJobSettings{{},0,{{0,1,2,3,4,5}},{{0,1,2,3,4,5,6}},0};
    int32_t mInfirmaryPayer=0,mInfirmaryThreshold=100;bool mInfirmaryHealOn=true;
    //! \brief Supplies the appended optional setting block used by the production seat save path.
    int32_t getInfirmaryPayer()const{return mInfirmaryPayer;}
    //! \brief Accepts only the two existing admission payer choices.
    void setInfirmaryPayer(int32_t payer){if(payer==0||payer==1)mInfirmaryPayer=payer;}
    //! \brief Accepts the configured discharge slider domain for the extracted seat loader.
    void setInfirmaryThreshold(int32_t threshold){if(threshold>=40&&threshold<=100&&(threshold-40)%10==0)mInfirmaryThreshold=threshold;}
    //! \brief Restores the optional treatment switch without affecting research state.
    void setInfirmaryHealOn(bool healOn){mInfirmaryHealOn=healOn;}
    //! \brief Fixture storage for the ghost room block that the extracted seat load and save paths handle.
    std::set<std::string> mGhostBellTargets;double mEctoplasmLevels=0.0;GhostProduct mGhostProduct=GhostProduct::mana;bool mGhostRevive=false;
    bool mHadLibrary=false;
    int32_t mMerchantMargin=10,mLabMode=0;std::string mMerchantMode="fair";double mMerchantGoldRemainder=0.0;
    //! \brief Stores the shared room settings parsed by the actual optional save block.
    void setMerchantSettings(int32_t margin,const std::string& mode){mMerchantMargin=margin;mMerchantMode=mode;}
    //! \brief Stores the laboratory mode parsed by the actual optional save block.
    void setLabMode(int32_t mode){mLabMode=mode;}
    std::vector<std::pair<int32_t,uint32_t>> mStoredSpecialBoxes;
    void addStoredSpecial(GiftBoxType type,uint32_t amount){mStoredSpecialBoxes.push_back(std::pair<int32_t,uint32_t>(static_cast<int32_t>(type),amount));}
    int32_t mSkillPoints=0;double mSkillPointsRemainder=0.0;const Skill* mCurrentSkill=nullptr;
    SkillType mCurrentSkillType=SkillType::nullSkillType;float mCurrentSkillProgress=0;
    bool mGuiSkillNeedsRefresh=false;
    std::vector<SkillType> mSkillDone,mSkillPending,mSkillNotAllowed;
    //! \brief Free level one entries the level withholds ([SkillNotFree]), read and written by the extracted load and save.
    std::vector<SkillType> mSkillNotFree;
    //! \brief Fixture list for the optional arrival history that the seat load and save paths handle.
    std::vector<std::string> mAnnouncedCreatureClasses;
    std::map<SkillType,uint32_t> mResearchLevels;
    Seat(){player.seat=this;}
    Player* getPlayer() {return &player;}
    Player* getPlayer() const {return const_cast<Player*>(&player);}
    std::vector<std::pair<SpellType,uint32_t>> mSpellCooldownsLoaded;
    //! \brief Fixture storage for the hand cooldown that the extracted seat loader reads.
    double mHandCooldownLoaded=0.0;
    bool isSkilling()const{return mCurrentSkill!=nullptr;}
    uint32_t getNbRooms(RoomType)const{return 1;}
    const std::vector<SkillType>& getSkillDone()const{return mSkillDone;}
    const std::vector<SkillType>& getSkillPending()const{return mSkillPending;}
    const std::vector<SkillType>& getSkillNotAllowed()const{return mSkillNotAllowed;}
    bool addSkill(SkillType,bool=true);bool isSkillDone(SkillType)const;uint32_t getSkillLevel(SkillType)const;
    uint32_t getResearchLevelMax()const;
    bool isSkillNotAllowed(SkillType)const;
    bool isSkillNotFree(SkillType)const;int32_t getSkillCost(SkillType,uint32_t)const;
    uint32_t getQueuedSkillLevel(SkillType,const std::vector<std::pair<SkillType,int> >&)const;
    std::vector<std::pair<SkillType,int> > getQueuedLevels(const std::vector<SkillType>&)const;
    const char* getResearchGateFailure(SkillType,int,const std::vector<std::pair<SkillType,int> >&)const;
    bool canResearchLevel(SkillType,int,const std::vector<std::pair<SkillType,int> >&)const;
    void addFreeLevelOneSkills(std::vector<SkillType>&)const;
    void setResearchLevels(const std::map<SkillType,uint32_t>&);
    void completeResearch(SkillType);void addSkillPoints(int32_t);void setNextSkill(SkillType);
    void setSkillsDone(const std::vector<SkillType>&);void setSkillTree(const std::vector<SkillType>&);
    bool load(std::istream& is);void save(std::ostream& os)const;
};
DEFINITIONS
bool Seat::load(std::istream& is){std::string str;LOAD return true;}
void Seat::save(std::ostream& os)const{SAVE}
Player* activePlayer;
Player* getPlayer(){return activePlayer;}
bool decodeSkills(ODPacket& packetReceived){DECODE}
struct ClientSocket {Player* getPlayer(){return activePlayer;}};
bool requestSkills(ODPacket& packetReceived){ClientSocket socket;ClientSocket* clientSocket=&socket;REQUEST}
int checks=0;
void check(bool value,const std::string& name){++checks;if(!value)throw std::runtime_error(name);}
void near(double a,double b,const std::string& name){check(std::abs(a-b)<1e-7,name);}
//! \brief Exercises research progression, tab gates, effects and persistence against production code.
//! \brief Exercises research progression, gates, persistence and configured effects.
int main(int argc,char** argv){try {
    std::ifstream config(argv[1]);std::string line;bool inFree=false,inEffects=false;
    while(std::getline(config,line)){line=line.substr(0,line.find('#'));std::istringstream row(line);std::string key;int points;
        if(line.find("[FreeLevelOne]")!=std::string::npos){inFree=true;continue;}
        if(line.find("[/FreeLevelOne]")!=std::string::npos){inFree=false;continue;}
        if(line.find("[ResearchEffects]")!=std::string::npos){inEffects=true;continue;}
        if(line.find("[/ResearchEffects]")!=std::string::npos){inEffects=false;continue;}
        if(inFree){if(row>>key)ConfigManager::getSingleton().freeLevelOne.insert(key);continue;}
        if(inEffects){std::string effect,mode;ConfigManager::ResearchEffectLine entry;
            if(row>>key>>effect>>mode>>entry.mValues[0]>>entry.mValues[1]>>entry.mValues[2]){
                entry.mMode=mode=="add"?ConfigManager::ResearchEffectMode::add:(mode=="dev"?ConfigManager::ResearchEffectMode::dev:ConfigManager::ResearchEffectMode::mul);
                ConfigManager::getSingleton().effects[key+" "+effect]=entry;}
            continue;}
        if(row>>key>>points && key[0]!='#')ConfigManager::getSingleton().points[key]=points;}
    std::vector<SkillType> all;
    for(uint32_t i=1;i<static_cast<uint32_t>(SkillType::countSkill);++i)
        if(!Skills::isRewardSkill(static_cast<SkillType>(i)))all.push_back(static_cast<SkillType>(i));
    check(all.size()==72,"all 72 research entries (65, the 6 new spells and the research Portal)");
    check(ConfigManager::getSingleton().freeLevelOne.size()==6,"six free level one entries in skills.cfg");
    const std::vector<std::pair<SkillType,int> > none;
    // The research tree: tabs, tiers and parents of the production constructor
    check(SkillManager::getSkillTab(SkillType::roomTreasury)==SkillTab::rooms&&SkillManager::getSkillTab(SkillType::keeperDominion)==SkillTab::rooms,"Dominion stands in the Rooms tab");
    check(SkillManager::getSkillTab(SkillType::trapDoorWooden)==SkillTab::traps&&SkillManager::getSkillTab(SkillType::keeperHeartMending)==SkillTab::traps,"Heart Mending stands in the Traps tab");
    check(SkillManager::getSkillTab(SkillType::spellSummonWorker)==SkillTab::spells&&SkillManager::getSkillTab(SkillType::keeperManaFlow)==SkillTab::spells,"Mana Flow stands in the Spells tab");
    {std::vector<SkillType> rooms,traps,spells;SkillManager::listTabSkills(SkillTab::rooms,rooms);SkillManager::listTabSkills(SkillTab::traps,traps);SkillManager::listTabSkills(SkillTab::spells,spells);
     check(rooms.size()==26&&traps.size()==21&&spells.size()==25,"26 (the research Portal included) + 21 + 25 entries in the three tabs");}
    // The portal rule: level 1 of the research Portal comes with the first claimed portal and is never researched;
    // levels 2 and 3 are researched, and the research Portal is no entry of the tab gates of the other entries
    {std::vector<SkillType> withoutPortal;for(SkillType type:all)if(type!=SkillType::roomPortal)withoutPortal.push_back(type);
     Seat portal;portal.setSkillsDone(withoutPortal);portal.setSkillTree({SkillType::roomPortal});
     check(portal.mSkillPending.empty(),"level 1 of the research Portal is never researched");
     portal.addSkill(SkillType::roomPortal,false);portal.setSkillTree({SkillType::roomPortal});
     check(portal.mSkillPending==std::vector<SkillType>{SkillType::roomPortal},"level 2 of the research Portal is researched");
     check(!ConfigManager::getSingleton().isSkillFreeLevelOne("roomPortal"),"the research Portal is no free level one entry");
     std::vector<SkillType> rooms;SkillManager::listTabSkills(SkillTab::rooms,rooms);std::vector<std::pair<SkillType,int> > queued;
     for(SkillType type:rooms)if(type!=SkillType::roomPortal)queued.push_back(std::make_pair(type,1));
     Seat gate;check(gate.canResearchLevel(SkillType::roomTreasury,3,{std::make_pair(SkillType::roomTreasury,2)})==false,"level 3 needs the entries of the tab");
     std::vector<std::pair<SkillType,int> > full=queued;full.push_back(std::make_pair(SkillType::roomTreasury,2));
     check(gate.canResearchLevel(SkillType::roomTreasury,3,full),"the research Portal at level 0 does not block level 3 of the other entries");}
    {const Skill* mending=SkillManager::getSkill(SkillType::keeperHeartMending);
     check(mending->getDependencies().size()==1&&mending->getDependencies()[0]->getType()==SkillType::keeperHeartFortitude,"Heart Mending needs only Heart Fortitude");
     const Skill* banner=SkillManager::getSkill(SkillType::trapWatchBanner);
     check(banner->getDependencies().size()==2&&banner->getDependencies()[0]->getType()==SkillType::trapAlarm&&banner->getDependencies()[1]->getType()==SkillType::roomGuardRoom,"Watch Banner needs Alarm Trap and Guard Room");}
    {Seat reward;reward.setSkillTree({SkillType::spellSummonChampion});check(reward.mSkillPending.empty(),"the reward skill cannot be researched");}
    for(SkillType type:all){
        const Skill* skill=SkillManager::getSkill(type);check(skill!=nullptr,"catalog completeness");
        const int anchor=ConfigManager::getSingleton().points.at(Skills::toString(type));
        check(skill->getNeededSkillPoints()==(ConfigManager::getSingleton().isSkillFreeLevelOne(Skills::toString(type))?0:anchor),"level I costs the tier cost, 0 for a free level one entry");
        check(skill->getNeededSkillPoints(2)==2*anchor,"level II cost");
        check(skill->getNeededSkillPoints(3)==4*anchor,"level III cost");
        Seat s;s.setSkillsDone(all);check(s.getSkillLevel(type)==1,"legacy unlock means I");
        s.setSkillTree({type});s.addSkillPoints(2*anchor-1);
        check(s.getSkillLevel(type)==1 && s.mSkillPoints==2*anchor-1,"no premature upgrade");
        s.addSkillPoints(1);check(s.getSkillLevel(type)==2 && s.mSkillPoints==0 && s.mSkillPending.empty(),"II charged once and consumed");
        s.setSkillTree({type});s.addSkillPoints(4*anchor+13);
        check(s.getSkillLevel(type)==3 && s.mSkillPoints==13 && s.mSkillPending.empty(),"III and surplus points");
        s.setSkillTree({type});check(s.mSkillPending.empty(),"cap rejects fourth level");
        check(!s.addSkill(type) && s.getSkillLevel(type)==3,"gift unlock cannot alter upgrade");
        std::stringstream saved;s.save(saved);Seat loaded;
        check(loaded.load(saved) && loaded.getSkillLevel(type)==3 && loaded.mSkillPoints==13,"level and points save roundtrip");
    }
    // A new seat starts with the free level one entries (the seat start applies them the same way)
    std::vector<SkillType> startSkills;Seat probeSeat;probeSeat.addFreeLevelOneSkills(startSkills);
    check(startSkills.size()==6,"six entries are free at level I");
    {Seat sandboxLike;sandboxLike.mSkillNotAllowed={SkillType::roomLibrary};std::vector<SkillType> list;sandboxLike.addFreeLevelOneSkills(list);
     check(list.size()==5&&std::find(list.begin(),list.end(),SkillType::roomLibrary)==list.end(),"the level can forbid a free level one entry");}
    // A level can withhold a free level one entry ([SkillNotFree], the Tavern of the wing 1 levels): the seat does not
    // start with it, its level 1 costs the full tier cost, and the withheld list survives a save and load
    {Seat withheld;withheld.mSkillNotFree={SkillType::roomTavern};std::vector<SkillType> list;withheld.addFreeLevelOneSkills(list);
     check(list.size()==5&&std::find(list.begin(),list.end(),SkillType::roomTavern)==list.end(),"a withheld free level one entry is not given at the start");
     check(withheld.getSkillCost(SkillType::roomTavern,1)==100&&probeSeat.getSkillCost(SkillType::roomTavern,1)==0,"a withheld free entry pays its tier cost, an ordinary seat pays nothing");
     check(withheld.getSkillCost(SkillType::roomTavern,2)==200&&withheld.getSkillCost(SkillType::roomTreasury,1)==0,"levels II and the other free entries keep their cost");
     withheld.setSkillsDone(list);withheld.setSkillTree({SkillType::roomTavern});withheld.addSkillPoints(99);
     check(withheld.getSkillLevel(SkillType::roomTavern)==0,"the withheld Tavern is not done before its cost is paid");
     withheld.addSkillPoints(1);check(withheld.getSkillLevel(SkillType::roomTavern)==1,"the withheld Tavern is researched with its tier cost");
     std::stringstream kept;withheld.save(kept);
     check(kept.str().find("[SkillNotFree]\nroomTavern\n[/SkillNotFree]")!=std::string::npos,"the withheld list is saved");
     Seat restored;check(restored.load(kept)&&restored.mSkillNotFree==std::vector<SkillType>{SkillType::roomTavern},"the withheld list survives a save and load");
     std::stringstream none;probeSeat.save(none);check(none.str().find("[SkillNotFree]")==std::string::npos,"a seat without withheld entries saves no block");
     std::stringstream bad("[SkillDone] roomLibrary [/SkillDone] [SkillNotFree] roomNothing [/SkillNotFree] [SkillNotAllowed] [/SkillNotAllowed] [SkillPending] [/SkillPending]");
     Seat rejected;check(!rejected.load(bad),"an unknown withheld entry is rejected");}
    Seat fresh;fresh.setSkillsDone(startSkills);
    check(fresh.getSkillLevel(SkillType::roomTreasury)==1&&fresh.getSkillLevel(SkillType::spellSummonWorker)==1,"free entries are at level I at the start");
    Seat gifted;gifted.setSkillsDone(startSkills);gifted.setSkillTree({SkillType::roomTrainingHall});
    gifted.addSkill(SkillType::roomTrainingHall);gifted.addSkillPoints(1000);
    check(gifted.getSkillLevel(SkillType::roomTrainingHall)==1 && gifted.mSkillPending.empty(),"gift cannot silently start an unselected upgrade");
    fresh.setSkillTree({SkillType::roomTrainingHall});fresh.addSkillPoints(250);
    check(fresh.getSkillLevel(SkillType::roomTrainingHall)==1,"actual first unlock");
    fresh.setSkillTree({SkillType::roomWorkshop,SkillType::roomWorkshop});
    check(fresh.mSkillPending.size()==1&&fresh.mSkillPending[0]==SkillType::roomWorkshop,"only the duplicate entry is dropped, the valid one stays");
    fresh.mSkillNotAllowed={SkillType::roomTrainingHall};fresh.setSkillTree({SkillType::roomTrainingHall});
    check(fresh.mSkillPending.empty(),"map-disabled upgrade rejected");
    fresh.mSkillNotAllowed.clear();fresh.setSkillTree({SkillType::trapBoulder});
    check(fresh.mSkillPending.empty(),"locked dependencies rejected");
    // Levels I: a parent counts when it is done or queued earlier, or when the level does not allow it
    {Seat g;g.setSkillsDone(startSkills);
     g.setSkillTree({SkillType::roomArena});check(g.mSkillPending.empty(),"Arena without Training Hall is dropped");
     g.setSkillTree({SkillType::roomArena,SkillType::roomTrainingHall});check(g.mSkillPending.size()==1&&g.mSkillPending[0]==SkillType::roomTrainingHall,"a parent queued later does not count, the valid entry stays");
     g.setSkillTree({SkillType::roomTrainingHall,SkillType::roomArena,SkillType::keeperDominion});check(g.mSkillPending.size()==3,"parents queued earlier count");
     Seat denied;denied.setSkillsDone(startSkills);denied.mSkillNotAllowed={SkillType::roomTrainingHall};
     denied.setSkillTree({SkillType::roomArena});check(denied.mSkillPending.size()==1,"a parent the level does not allow counts as fulfilled");
     std::vector<SkillType> chain;SkillManager::getSkill(SkillType::roomArena)->buildDependencies(startSkills,denied.mSkillNotAllowed,chain);
     check(chain.size()==1&&chain[0]==SkillType::roomArena,"the dependency chain skips a parent the level does not allow");
     check(SkillManager::getSkill(SkillType::roomArena)->canBeSkilled(startSkills,denied.mSkillNotAllowed)&&!SkillManager::getSkill(SkillType::roomArena)->canBeSkilled(startSkills,{}),"canBeSkilled honours the allowed list");}
    // Levels II and III: half (rounded up) and all of the allowed entries of the tab need level I
    {Seat g;g.setSkillsDone(startSkills);
     check(!g.canResearchLevel(SkillType::roomTreasury,2,none),"level II waits for 13 of 25 rooms at level I (5 present)");
     std::vector<std::pair<SkillType,int> > four={{SkillType::roomTrainingHall,1},{SkillType::roomWorkshop,1},{SkillType::roomBridgeWooden,1},{SkillType::roomGuardRoom,1},{SkillType::roomToilet,1},{SkillType::roomMerchant,1},{SkillType::roomHerbGarden,1},{SkillType::roomCasino,1}};
     check(g.canResearchLevel(SkillType::roomTreasury,2,four),"level II opens with 13 of 25 rooms (queued entries count)");
     std::vector<std::pair<SkillType,int> > three(four.begin(),four.begin()+7);
     check(!g.canResearchLevel(SkillType::roomTreasury,2,three),"12 of 25 rooms are not enough");
     g.setSkillTree({SkillType::roomTrainingHall,SkillType::roomWorkshop,SkillType::roomBridgeWooden,SkillType::roomTreasury});
     check(g.mSkillPending.size()==3,"the queue drops only the level II entry that has no gate yet");
     g.setSkillTree({SkillType::roomTrainingHall,SkillType::roomWorkshop,SkillType::roomBridgeWooden,SkillType::roomGuardRoom,SkillType::roomToilet,SkillType::roomMerchant,SkillType::roomHerbGarden,SkillType::roomCasino,SkillType::roomTreasury});
     check(g.mSkillPending.size()==9,"the queue accepts level II once 13 entries are done or queued");
     check(!g.canResearchLevel(SkillType::roomTreasury,3,four),"level III needs the entry at level II");
     Seat done;done.setSkillsDone(startSkills);
     std::vector<SkillType> allRooms;SkillManager::listTabSkills(SkillTab::rooms,allRooms);
     std::vector<SkillType> doneList=startSkills;for(SkillType t:allRooms)if(std::find(doneList.begin(),doneList.end(),t)==doneList.end())doneList.push_back(t);
     done.setSkillsDone(doneList);done.mResearchLevels[SkillType::roomTreasury]=2;
     check(done.canResearchLevel(SkillType::roomTreasury,3,none),"level III opens when every room has level I");
     done.mSkillDone.erase(std::find(done.mSkillDone.begin(),done.mSkillDone.end(),SkillType::keeperDominion));
     check(!done.canResearchLevel(SkillType::roomTreasury,3,none),"level III waits for the last room");
     done.mSkillNotAllowed={SkillType::keeperDominion};
     check(done.canResearchLevel(SkillType::roomTreasury,3,none),"an entry the level does not allow is not counted");
     check(!done.canResearchLevel(SkillType::keeperDominion,1,none)&&!done.canResearchLevel(SkillType::spellSummonChampion,1,none),"not allowed and reward skills cannot be queued");}
    std::vector<SkillType> automatic;SkillManager::buildRandomPendingSkillsForSeat(automatic,&fresh);
    fresh.setSkillTree(automatic);check(fresh.mSkillPending==automatic && !automatic.empty(),"autofill includes legal unlocks and upgrades");
    fresh.addSkillPoints(100000);check(fresh.mSkillPending.empty(),"large research surplus drains full selected queue");
    check(fresh.getSkillLevel(SkillType::roomTrainingHall)==2,"autofill upgrades unlocked item only once");
    Seat resumed;resumed.setSkillsDone(all);resumed.setSkillTree({SkillType::trapCannon,SkillType::trapSpike});resumed.addSkillPoints(125);
    check(resumed.mSkillPoints==125,"partial progress of the first upgrade is kept");
    std::stringstream saved;resumed.save(saved);Seat loaded;check(loaded.load(saved),"pending upgrade save loads");
    std::vector<SkillType> pending=loaded.mSkillPending;loaded.setSkillTree(pending);loaded.addSkillPoints(75);
    check(loaded.getSkillLevel(SkillType::trapCannon)==2 && loaded.mSkillPending==std::vector<SkillType>{SkillType::trapSpike},"resume partial upgrade with order retained");
    std::stringstream old("[SkillDone] roomLibrary [/SkillDone] [SkillNotAllowed] [/SkillNotAllowed] [SkillPending] roomTrainingHall [/SkillPending]");
    Seat legacy;check(legacy.load(old) && legacy.getSkillLevel(SkillType::roomLibrary)==1 && legacy.mSkillPoints==0,"old save without extension");
    check(!legacy.mHadLibrary && legacy.mStoredSpecialBoxes.empty(),"old save has no lost library and no stored specials");
    check(legacy.getTavernPayer()==TavernPayer::keeper && legacy.getSpaPayer()==SpaPayer::keeper &&
          legacy.getCasinoPayout()==CasinoPayout::smiles,"old save keeps human keeper room defaults");
    // Shared room settings travel through the same production save blocks as research progress.
    {Seat keeper;keeper.setSkillsDone(all);keeper.mResearchLevels[SkillType::roomLibrary]=2;keeper.mSkillPoints=125;
     keeper.setTavernPayer(TavernPayer::creature);keeper.setSpaPayer(SpaPayer::creature);keeper.setCasinoPayout(CasinoPayout::money);
     std::stringstream kept;keeper.save(kept);
     check(kept.str().find("[PleasureRoomSettings]\t1\t1\t0\t[/PleasureRoomSettings]")!=std::string::npos,"shared room settings save the configured values");
     Seat restored;check(restored.load(kept) && restored.getTavernPayer()==TavernPayer::creature &&
         restored.getSpaPayer()==SpaPayer::creature && restored.getCasinoPayout()==CasinoPayout::money &&
         restored.getSkillLevel(SkillType::roomLibrary)==2 && restored.mSkillPoints==125,"shared room settings and research progress survive together");
     for(const std::string& block:{"2 0 1 [/PleasureRoomSettings]", "0 2 1 [/PleasureRoomSettings]",
         "0 0 2 [/PleasureRoomSettings]", "0 0 [/PleasureRoomSettings]", "0 0 1 [/WrongBlock]"}){
      std::stringstream badSettings("[SkillDone] roomLibrary [/SkillDone] [PleasureRoomSettings] "+block+" [SkillNotAllowed] [/SkillNotAllowed] [SkillPending] [/SkillPending]");
      Seat rejected;check(!rejected.load(badSettings),"malformed shared room settings rejected");}}
    {Seat keeper;keeper.setSkillsDone(all);keeper.mHadLibrary=true;
     keeper.addStoredSpecial(GiftBoxType::mana,50000);keeper.addStoredSpecial(GiftBoxType::healAll,0);keeper.addStoredSpecial(GiftBoxType::mana,7);
     std::stringstream kept;keeper.save(kept);Seat restored;
     check(restored.load(kept) && restored.mHadLibrary,"the lost library state survives a save and load");
     check(restored.mStoredSpecialBoxes==keeper.mStoredSpecialBoxes && restored.mStoredSpecialBoxes.size()==3,"stored specials survive a save and load in order");
     std::stringstream nothing;Seat plain;plain.setSkillsDone(all);plain.save(nothing);Seat plainLoaded;
     check(plainLoaded.load(nothing) && !plainLoaded.mHadLibrary && plainLoaded.mStoredSpecialBoxes.empty(),"a seat without them saves no block");
     for(const std::string& block:{"[StoredSpecials] 1 0 5 [/StoredSpecials]", "[StoredSpecials] 1 13 5 [/StoredSpecials]", "[StoredSpecials] 2 1 5 [/StoredSpecials]"}){
      std::stringstream badSpecial("[SkillDone] roomLibrary [/SkillDone] "+block+" [SkillNotAllowed] [/SkillNotAllowed] [SkillPending] [/SkillPending]");
      Seat rejected;check(!rejected.load(badSpecial),"malformed stored special rejected");}}
    for(const std::string& block:{"-1 0", "0 1 roomLibrary 4", "0 1 trapCannon 2", "0 2 roomLibrary 2 roomLibrary 3"}){
        std::stringstream bad("[SkillDone] roomLibrary [/SkillDone] [ResearchProgress] "+block+" [/ResearchProgress] [SkillNotAllowed] [/SkillNotAllowed] [SkillPending] [/SkillPending]");
        Seat rejected;check(!rejected.load(bad),"malformed save rejected");
    }
    Seat receiver;receiver.world.server=false;activePlayer=&receiver.player;
    ODPacket packet;packet<<uint32_t(2)<<SkillType::trapCannon<<uint32_t(3)<<SkillType::roomLibrary<<uint32_t(2);
    check(decodeSkills(packet) && receiver.getSkillLevel(SkillType::trapCannon)==3 && receiver.getSkillLevel(SkillType::roomLibrary)==2,"actual client packet parser");
    ODPacket bad;bad<<uint32_t(1)<<SkillType::trapCannon<<uint32_t(4);check(!decodeSkills(bad),"invalid network level rejected");
    ODPacket truncated;truncated<<uint32_t(1)<<SkillType::trapCannon;check(!decodeSkills(truncated),"truncated level packet rejected");
    Seat host;host.setSkillsDone(all);activePlayer=&host.player;
    ODPacket request;request<<uint32_t(1)<<SkillType::trapCannon<<uint32_t(2);
    check(requestSkills(request) && host.mSkillPending==std::vector<SkillType>{SkillType::trapCannon},"actual server accepts II request");
    host.addSkillPoints(200);ODPacket stale;stale<<uint32_t(1)<<SkillType::trapCannon<<uint32_t(2);
    check(requestSkills(stale) && host.mSkillPending.empty(),"stale II request cannot silently queue III");
    using T=SkillType;
    // The effect of each research level comes from the [ResearchEffects] lines of skills.cfg (mul, add and dev modes);
    // a level 0 skill and a skill/effect pair without a line leave the base unchanged
    struct Effect{T type;const char* effect;double base,first,second,third;};
    const Effect effects[]={
        {T::roomTreasury,"GoldPerTile",1000,1000,1250,1500},{T::roomDormitory,"SleepRecovery",1.5,1.5,1.8,2.1},
        {T::roomInfirmary,"HealTime",60,60,48,40.02},
        {T::roomHatchery,"LayInterval",15,15,12,12},{T::roomHatchery,"Capacity",1,1,1,1.5},
        {T::roomLibrary,"PointsPerWork",5,5,6,7},{T::roomTrainingHall,"XpPerHit",5,5,6,6},{T::roomWorkshop,"PointsPerWork",5,5,6,7},
        {T::roomGuardRoom,"WakefulnessPerDuty",0.5,0.5,0.4,0.3335},{T::roomCasino,"Fee",.1,.1,.12,.14},{T::roomCasino,"Mood",180,180,216,252},
        {T::roomArena,"LevelCap",20,20,26.66666,40},{T::roomPrison,"Capacity",1,1,1.5,2},{T::roomPrison,"SkeletonLevel",1,1,2,3},
        {T::roomCrypt,"LichCorpses",10,10,8,6},{T::roomCrypt,"LichLevel",0,0,1,2},
        {T::roomGhostRoom,"EctoplasmLevels",10,10,8,6},{T::roomGhostRoom,"BoxCapacity",1,1,2,3},
        {T::roomGhostRoom,"BeamRange",1,1,2,3},{T::roomGhostRoom,"CatchTime",20,20,16,13.34},
        {T::roomGhostRoom,"RevivePrice",14000,14000,12000,10000},{T::roomBridgeWooden,"ClaimResistance",1,1,1.25,1.5},{T::roomBridgeStone,"ClaimResistance",1,1,1.5,2},
        {T::roomTorture,"ConversionSpeed",1,1,1.218,1.436},{T::roomTemple,"PrayerMana",60,60,72,84},
        {T::keeperDominion,"CreatureLimit",0,2,4,6},{T::tavernBeer,"PortalCooldown",50,50,45,40},
        {T::trapCannon,"Damage",20.5,92.25,217.915,386.63},{T::trapSpike,"Damage",10,45,106.3,188.6},
        {T::trapAlarm,"Reload",100,100,80,66.7},{T::trapFear,"Duration",20,20,23.462,26.74},{T::trapFreeze,"Duration",28,28,32.8468,37.436},
        {T::trapWatchBanner,"AuraRadius",7,7,8.75,10.5},{T::trapTrigger,"Radius",1,1,2,3},
        {T::trapDoorWooden,"HP",200,368,576.4,1808.8},{T::trapDoorRuned,"HP",1200,2208,3458.4,10852.8},{T::trapDoorRuned,"Damage",30.75,138.375,326.8725,579.945},
        {T::keeperHeartFortitude,"HeartHP",10000,16980,24740,60000},{T::keeperHeartMending,"HeartHeal",2.5,4.245,6.185,15},{T::keeperManaFlow,"HeartMana",30,33,36,39},
        {T::spellSummonWorker,"Price",1400,1400,1260,1120},{T::spellCreatureHeal,"HealPerTurn",10.25,46.125,108.9575,193.315},
        {T::spellCreatureHaste,"Speed",1.5,1.5,1.65,1.8},{T::spellEyeEvil,"Duration",10,10,15,20},{T::spellEyeEvil,"Radius",3,3,4,5},
        {T::spellCreatureDefense,"Bonus",5,20.8,44.55,79.2},{T::spellCreatureStrength,"Factor",1.1,1.1,1.15,1.2},{T::spellCreatureWeak,"Factor",.75,.75,.625,.5},
        {T::spellCreatureSlow,"Factor",.5,.5,.45,.4},{T::spellCallToWar,"Lifetime",50,50,65,80},
        {T::spellCreatureExplosion,"Damage",14,63,148.82,264.04},{T::spellPossess,"ManaPerSecond",40,40,32,26.68},
        {T::spellDefector,"Duration",35,35,41.0585,46.795},{T::spellCreateGold,"Gold",1000,1000,1250,1500}};
    for(const auto& effect:effects){
        const std::string name=Skills::toString(effect.type)+" "+effect.effect;
        near(SkillManager::getResearchValue(effect.type,0,effect.base,effect.effect),effect.base,name+": not researched leaves the base");
        near(SkillManager::getResearchValue(effect.type,1,effect.base,effect.effect),effect.first,name+": level I");
        near(SkillManager::getResearchValue(effect.type,2,effect.base,effect.effect),effect.second,name+": level II");
        near(SkillManager::getResearchValue(effect.type,3,effect.base,effect.effect),effect.third,name+": level III");
        near(SkillManager::getResearchValue(effect.type,3,effect.base,"NoSuchEffect"),effect.base,name+": an effect without a line leaves the base");
    }
    near(SkillManager::getResearchValue(T::trapCannon,3,10,"Reload"),10,"a skill without a line for the effect leaves the base");
    // The seat overload uses the level the seat has researched; a missing seat counts as not researched
    {Seat researched;researched.setSkillsDone({T::trapCannon});researched.mResearchLevels[T::trapCannon]=2;
     near(SkillManager::getResearchValue(&researched,T::trapCannon,10,"Damage"),106.3,"the seat level selects the value");
     near(SkillManager::getResearchValue(&researched,T::trapSpike,10,"Damage"),10,"a skill the seat has not researched leaves the base");
     near(SkillManager::getResearchValue(static_cast<const Seat*>(nullptr),T::trapCannon,10,"Damage"),10,"no seat leaves the base");}
    // The mode dev keeps the distance from one: 1 + (base - 1) x value
    near(SkillManager::getResearchValue(T::spellCreatureStrength,2,1.2,"Factor"),1.3,"dev mode scales the deviation from one");
    std::cout<<"CHECKS="<<checks<<" FAILURES=0\n";
}catch(const std::exception& e){std::cerr<<"CHECK "<<checks<<": "<<e.what()<<"\n";return 1;}}
'''
gift_header = (root / "source/entities/GiftBoxEntity.h").read_text(encoding="utf-8")
gift_enum = gift_header[gift_header.index("enum class GiftBoxType"):]
gift_enum = gift_enum[:gift_enum.index("};") + 2]
room_enums = "\n".join(function((root / "source/rooms" / header).read_text(encoding="utf-8"),
                                  "enum class " + name) + ";"
                       for header, name in [("RoomTavern.h", "TavernPayer"), ("RoomSpa.h", "SpaPayer"),
                                            ("RoomCasino.h", "CasinoPayout")])
for key, value in {"GIFTBOXENUM": gift_enum, "PLEASUREROOMENUMS": room_enums,
                   "DEFINITIONS": definitions, "LOAD": load, "SAVE": save,
                   "DECODE": decode, "REQUEST": request}.items():
    probe = probe.replace(key, value)
# The messages are text references (utils/Translation.h); the probe has no language system, SkillType.cpp is linked to
# the stand-in
probe = probe.replace("enum class ServerNotificationType {skillsDone,skillTree,chatServer};",
                      (Path(__file__).resolve().parent / "translation_probe_stub.h").read_text()
                      + "\nenum class ServerNotificationType {skillsDone,skillTree,chatServer};", 1)

with tempfile.TemporaryDirectory(prefix="research-progression-") as directory:
    work = Path(directory)
    cpp = work / "check.cpp"
    cpp.write_text(probe, encoding="utf-8")
    executable = work / "check.exe"
    subprocess.run([
        "cl", "/nologo", "/EHsc", "/MD", "/std:c++17",
        f"/I{root / 'source'}", f"/I{prefix / 'include'}", f"/I{prefix / 'include/OGRE'}",
        str(cpp), str(root / "source/network/ODPacket.cpp"), str(root / "source/game/SkillType.cpp"), str(root / "source/utils/NameAliases.cpp"), str(root / "source/ai/AiSaveFormat.cpp"),
        f"/Fe:{executable}", "/link", f"/LIBPATH:{prefix / 'lib'}",
        "OgreMain.lib", "sfml-network.lib", "sfml-system.lib"
    ], cwd=work, check=True)
    if content_packages.has_content(root):
        # the joined table, as the game reads it
        skills = work / "skills.cfg"
        skills.write_text(content_packages.read_text(root, "config/skills.cfg"), encoding="utf-8")
        subprocess.run([str(executable), str(skills)], cwd=work, check=True)
    else:
        content_packages.unchecked("check_research_progression", ["probe run on config/skills.cfg (own rows)"])
