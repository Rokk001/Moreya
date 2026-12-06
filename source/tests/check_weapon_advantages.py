"""Check the weapon advantages and the outfit rule of arriving creatures (plan DROP-ITEMS-ROSTER section 11).

This check compiles C++ (cl in the PATH): the actual item definition, instance, skill tree, weapon advantage, rating and
outfit code runs against the bounded world fixtures of item_probe_support with fixed values and a controllable draw
source. It covers the parsing of Creature, CreatureBonus and TreeBonus, the creature advantage only for its creature,
the skill tree advantage only for a wearer with a skill point in the tree (the free pre-skill rank not counted), the
strengthening of the skill values, the tooltip and Dungeonbook lines, Creature::rateItem with both advantages and the
outfit rule 11.3d (chance per slot, quality split within the level limits, potions per group, main skill tree, separate
body, potion and inventory slots, the creature's own weapon item). The probe items are part of this check; the
catalogue, the skill trees and the settings come from the content packages (scripts/content_packages.py); without the
content the probe is named as not checked.
"""
import sys

from item_probe_support import ROOT, catalogue_fixture, creature_fixture, compile_and_run, function, source

sys.path.insert(0, str(ROOT / "scripts"))
import content_packages  # noqa: E402

#: The game data files the probe reads
CONTENT_FILES = ("config/items.cfg", "config/potions.cfg", "config/creatureSkills.cfg")


def main():
    """Run the weapon advantage and outfit probe, or name it as not checked without the content."""
    # The worn weapon model is taken from the names of ItemAdvantages::wornMeshNames, the first one the resources have;
    # a worn weapon item shows the base values of the weapon its wearer holds in that hand
    render = function(source("source/render/RenderManager.cpp"), "void RenderManager::rrCreateWeapon(")
    assert "ItemAdvantages::wornMeshNames(" in render and 'resourceExistsInAnyGroup(candidate + ".mesh")' in render
    # The worn model shows its quality only by its make: no tint, glow or rim on its materials (plan 11.8)
    assert 'setDiffuse(' not in render and 'setAmbient(' not in render and 'QUALITY_TINTS' not in render
    # No weapon has a model name of its own any more (the former RustySword case), and a missing quality model keeps
    # the Poor model instead of naming a mesh the resources do not have (plan 11.7)
    assert 'RustySword' not in render and 'candidates.back()' not in render
    fill = function(source("source/entities/Creature.cpp"), "void Creature::fillItemSlotWindows(")
    assert "heldWeapon = slot == 0 ? creature->mWeaponR : creature->mWeaponL;" in fill
    missing = [name for name in CONTENT_FILES if content_packages.data_file(ROOT, name) is None]
    if missing and not content_packages.has_content(ROOT):
        content_packages.unchecked("check_weapon_advantages", ["weapon advantage probe (" + ", ".join(missing) + ")"])
        return
    checks = r'''
//! \brief Counts all actual held item and potion instances after a production arrival roll.
std::pair<uint32_t,uint32_t> heldCounts(const Creature& creature) {
    uint32_t items=0,potions=0;
    for(const std::unique_ptr<ItemInstance>& item:creature.mEquipment) if(item.get()!=nullptr) ++items;
    for(const std::unique_ptr<ItemInstance>& item:creature.mInventory) if(item.get()!=nullptr&&!item->isGhostGood()) { if(item->mPotionId.empty()) ++items; else ++potions; }
    for(const std::unique_ptr<ItemInstance>& item:creature.mPotionSlots) if(item.get()!=nullptr) ++potions;
    for(const std::unique_ptr<ItemInstance>& item:creature.dropped) if(item.get()!=nullptr&&!item->isGhostGood()) { if(item->mPotionId.empty()) ++items; else ++potions; }
    return std::make_pair(items,potions);
}
//! \brief A controllable draw source for the outfit rule: it returns the listed numbers in order, then 0.99 (no slot).
struct ScriptedDraws {
    std::vector<double> values; size_t next=0;
    //! \brief The next scripted number.
    double draw() { return next<values.size()?values[next++]:0.99; }
};
//! \brief Two creature weapon items of the probe in the format of items.cfg: the Knight's own sword and the Orc's axe
//! with the same bonuses, each with its creature advantage and the Taunt (TNK_A1, Ironclad) tree advantage.
static const char* const ADVANTAGE_ITEMS =
    "[Item]\nId PROBE_KnightSword\nSlot weapon\nPath Ironclad\nGroup tank\nWeaponClass sword\nPoorEquipment none\n"
    "Creature Knight\nCreatureBonus MaxHP% 5\n"
    "[Quality]\nName Common\nDisplay Probe Knight Sword\nLevelMin 1\nPrice 100\nBonusCount 1 1\nBonus Damage% 2 2\nTreeBonus TNK_A1 10\n[/Quality]\n"
    "[Quality]\nName Epic\nDisplay Probe Knight Edge\nLevelMin 20\nPrice 1500 250\nBonusCount 1 1\nBonus Damage% 2 2\nTreeBonus TNK_A1 30\n[/Quality]\n"
    "[/Item]\n"
    "[Item]\nId PROBE_OrcSword\nSlot weapon\nPath Ironclad\nGroup tank\nWeaponClass sword\nPoorEquipment none\n"
    "Creature Orc\nCreatureBonus MaxHP% 5\n"
    "[Quality]\nName Common\nDisplay Probe Orc Sword\nLevelMin 1\nPrice 100\nBonusCount 1 1\nBonus Damage% 2 2\nTreeBonus TNK_A1 10\n[/Quality]\n"
    "[/Item]\n"
    "[Item]\nId PROBE_PlainSword\nSlot weapon\nPath Ironclad\nGroup tank\nWeaponClass sword\nPoorEquipment none\nCreature none\n"
    "[Quality]\nName Common\nDisplay Probe Plain Sword\nLevelMin 1\nPrice 100\nBonusCount 1 1\nBonus Damage% 2 2\n[/Quality]\n"
    "[/Item]\n";
//! \brief Parses the probe's creature weapon items with the actual parser and adds them to the catalogue.
void addAdvantageItems(GameMap& map) {
    std::stringstream input(ADVANTAGE_ITEMS); std::string line; ConfigManager& cfg=ConfigManager::getSingleton();
    while(std::getline(input,line)) if(line=="[Item]") { std::unique_ptr<ItemDefinition> item(ItemDefinition::load(input));
        check(item.get()!=nullptr,"parse creature weapon item"); map.mItemDefinitions.push_back(item.get()); cfg.items[item->getId()]=std::move(item); }
}
//! \brief Checks the weapon advantage rules with fixed values: parsing and network text, the creature advantage only
//! for its creature, the tree advantage only for a skilled tree (the free pre-skill rank not counted), the
//! strengthening of the rank values and the rating of Creature::rateItem (plan DROP-ITEMS-ROSTER 11.3, 11.4).
void checkWeaponAdvantages(GameMap& map,Seat& seat) {
    addAdvantageItems(map);
    const CreatureSkillTree::SkillTreeConfig& tree=ConfigManager::getSingleton().getCreatureSkillTree();
    const ItemDefinition* own=map.getItemDefinition("PROBE_KnightSword"); const ItemDefinition* other=map.getItemDefinition("PROBE_OrcSword");
    const ItemDefinition* plain=map.getItemDefinition("PROBE_PlainSword");
    check(own!=nullptr&&other!=nullptr&&plain!=nullptr,"probe weapon items parsed");
    check(own->getCreature()=="Knight"&&own->getCreatureBonus().first=="MaxHP%"&&own->getCreatureBonus().second==5,"creature and creature advantage parsed");
    check(plain->getCreature().empty()&&plain->getCreatureBonus().first.empty(),"Creature none is no creature");
    check(own->getQuality(Quality::common).mTreeBonuses.size()==1&&own->getQuality(Quality::common).mTreeBonuses[0].first=="TNK_A1"&&
        own->getQuality(Quality::epic).mTreeBonuses[0].second==30,"tree advantages parsed per quality");
    std::ostringstream text; own->exportToStream(text); std::stringstream again(text.str()); std::string tag; again>>tag;
    std::unique_ptr<ItemDefinition> copy(ItemDefinition::load(again));
    check(copy.get()!=nullptr&&copy->getCreature()=="Knight"&&copy->getCreatureBonus()==own->getCreatureBonus()&&
        copy->getQuality(Quality::epic).mTreeBonuses==own->getQuality(Quality::epic).mTreeBonuses,"advantages survive the network text");
    check(ItemAdvantages::isCreatureAdvantageFor(*own,"Knight")&&!ItemAdvantages::isCreatureAdvantageFor(*own,"Orc")&&
        !ItemAdvantages::isCreatureAdvantageFor(*plain,"Knight"),"creature advantage only for the creature of the weapon");
    // A tank with only the free rank of its pre-skill Taunt has skilled no tree; one point in Ironclad skills it
    static Weapon sword; sword.name="BasicSword"; sword.type="sword"; sword.hands=1;
    Creature knight(&map,&seat); knight.mLevel=10; knight.mWeaponR=&sword; knight.mSkillBuild.mRanks["TNK_A1"]=1;
    check(ItemAdvantages::skilledPaths(tree,knight.getSkillTypeInfo(),knight.mSkillBuild).empty(),"the free pre-skill rank skills no tree");
    const std::vector<std::pair<const ItemDefinition*,Quality>> worn={{own,Quality::epic}};
    check(ItemAdvantages::treeBonusPercent(tree,worn,"TNK_A1",ItemAdvantages::skilledPaths(tree,knight.getSkillTypeInfo(),knight.mSkillBuild))==0,
        "no tree advantage without a skill point in the tree");
    const double unskilled=knight.rateItem(*ItemInstance::create(*own,Quality::common));
    knight.mSkillBuild.mRanks["TNK_A1"]=2;
    const std::set<std::string> skilled=ItemAdvantages::skilledPaths(tree,knight.getSkillTypeInfo(),knight.mSkillBuild);
    check(skilled==std::set<std::string>{"ironclad"},"one skill point skills exactly its tree");
    check(ItemAdvantages::treeBonusPercent(tree,worn,"TNK_A1",skilled)==30&&ItemAdvantages::treeBonusPercent(tree,worn,"TNK_B1",skilled)==0,
        "Epic tree advantage of 30 percent on Taunt only");
    // Rating: own item with both advantages > the Orc's equal item > an equal item without advantages; the tree
    // advantage counts only once the tree is skilled
    const double ownRating=knight.rateItem(*ItemInstance::create(*own,Quality::common));
    const double otherRating=knight.rateItem(*ItemInstance::create(*other,Quality::common));
    const double plainRating=knight.rateItem(*ItemInstance::create(*plain,Quality::common));
    const ConfigManager& cfg=ConfigManager::getSingleton();
    check(std::abs(ownRating-unskilled-cfg.getItemSetting("ItemRating","TreeBonus"))<1e-9,"skilled tree adds the TreeBonus weight");
    check(std::abs(ownRating-otherRating-5*cfg.getItemSetting("ItemRating","MaxHP%"))<1e-9,"own creature adds its advantage weight");
    check(std::abs(otherRating-plainRating-cfg.getItemSetting("ItemRating","TreeBonus"))<1e-9,"foreign item keeps the tree advantage");
    check(ownRating>otherRating&&otherRating>plainRating,"creature prefers the item of its own creature and skill tree");
    // Strengthening of the rank values by the tree advantage (factor 1.3 = 30 percent)
    check(ItemAdvantages::scaleRankValue("TAUNT","7",1.3)=="9.1","Taunt lasts 30 percent longer");
    check(ItemAdvantages::scaleRankValue("PARRY_COUNTER","10",1.2)=="12","Riposte triggers 20 percent more often");
    check(ItemAdvantages::scaleRankValue("AURA_ALLY_StrengthChange","1.1",1.3)=="1.13","Aura of Might strength grows by its share");
    check(ItemAdvantages::scaleRankValue("FLURRY","1/0.6",1.2)=="1/0.72","Cleaving Spin damage grows in its factor");
    check(ItemAdvantages::scaleRankValue("WHIRLWIND","1/1",1.3)=="1/1.3","Buzzing Spin stun lasts 30 percent longer, the push stays");
    check(ItemAdvantages::scaleRankValue("TAUNT","7",1.0)=="7","factor 1 keeps the value");
    check(ItemAdvantages::scaleRaiseDeadDuration("RaiseDead 24 2 10 4 3 42 Skeleton",1.3)=="RaiseDead 24 2 10 4 3 55 Skeleton",
        "Raise the Fallen lasts 30 percent longer");
    // Tooltip lines: creature line and tree line, active for the Knight with Ironclad, greyed for the Orc
    ItemAdvantages::Wearer wearer=ItemAdvantages::makeWearer(tree,"Knight",knight.getSkillTypeInfo(),knight.mSkillBuild);
    const std::vector<std::string> lines=ItemAdvantages::describeLines(tree,*own,Quality::epic,wearer,1.4);
    check(lines.size()==2&&lines[0].find(ItemAdvantages::activeColour())==0&&lines[1].find(ItemAdvantages::activeColour())==0,
        "both advantages active for their wearer");
    const std::vector<std::string> foreign=ItemAdvantages::describeLines(tree,*own,Quality::epic,ItemAdvantages::Wearer(),1.4);
    check(foreign.size()==2&&foreign[0].find(ItemAdvantages::inactiveColour())==0&&foreign[1].find(ItemAdvantages::inactiveColour())==0,
        "both advantages greyed out without a wearer");
    check(ItemAdvantages::describeLines(tree,*plain,Quality::common,wearer,1.4).empty(),"a plain item has no advantage lines");
    check(!ItemAdvantages::describeActive(tree,worn,wearer).empty()&&ItemAdvantages::describeActive(tree,worn,ItemAdvantages::Wearer()).empty(),
        "the Dungeonbook line names only the advantages that act");
    // Worn weapon models per tree and quality (plan 11.3g): the own weapon model of the wearer for the item's tree, then
    // the quality model; the champion (no tree), shields and Poor keep the former names
    check(ItemAdvantages::wornMeshNames("BasicAxeOrc",Quality::rare,"weapon","Ironclad",true)==
        std::vector<std::string>{"BasicAxeOrc_Ironclad_rare","BasicAxeOrc_rare"},"weapon item shows the tree model first");
    check(ItemAdvantages::wornMeshNames("ShadowSword",Quality::epic,"weapon","Ironclad",false)==
        std::vector<std::string>{"ShadowSword_epic"},"the champion keeps the quality model");
    check(ItemAdvantages::wornMeshNames("OrcShield",Quality::common,"shield","Ironclad",true)==
        std::vector<std::string>{"OrcShield_common"},"a shield keeps the quality model");
    check(ItemAdvantages::wornMeshNames("BasicAxeOrc",Quality::poor,"weapon","Ironclad",true)==
        std::vector<std::string>{"BasicAxeOrc"},"Poor shows the Poor model");
    // A worn weapon item keeps its own name and shows the type and base values of the weapon its wearer holds
    std::unique_ptr<ItemInstance> wornSword=ItemInstance::create(*own,Quality::common);
    const std::string card=wornSword->describeTooltip(&map,&sword,12);
    check(card.find("Probe Knight Sword")!=std::string::npos&&card.find(sword.getDisplayName())==std::string::npos,
        "worn weapon item keeps its own name with a held weapon");
    check(wornSword->describe(&map,&sword).find("sword")!=std::string::npos,"worn weapon item shows the held weapon's type");
    // Weapon power (plan 11.3f): Poor 1.5, Common 1.8, Rare 2.25, Epic 3 from global.cfg
    const double powers[4]={1.5,1.8,2.25,3.0};
    for(size_t rank=0;rank<4;++rank) check(ItemInstance::getWeaponPower(static_cast<Quality>(rank))==powers[rank],"weapon power per quality");
    Creature bare(&map,&seat); check(bare.getWeaponPower()==1.0,"no weapon, no weapon power");
    Creature holder(&map,&seat); holder.mWeaponR=&sword; check(holder.getWeaponPower()==1.5,"own weapon in the hand is Poor");
    holder.mEquipment[0]=ItemInstance::create(*own,Quality::epic); check(holder.getWeaponPower()==3.0,"worn Epic weapon item");
    holder.mEquipment[0]=ItemInstance::create(*plain,Quality::common); check(holder.getWeaponPower()==1.8,"worn Common weapon item");
    holder.definition.group="tank";
    check(holder.getWeaponPowerFor(ItemAdvantages::WeaponPowerUse::attack)==1.8&&holder.getWeaponPowerFor(ItemAdvantages::WeaponPowerUse::heal)==1.8&&
        holder.getWeaponPowerFor(ItemAdvantages::WeaponPowerUse::damageSkill)==1.0&&holder.getWeaponPowerFor(ItemAdvantages::WeaponPowerUse::work)==1.0,
        "tank: normal attacks and self heals");
    struct Use { const char* group; bool attack, damageSkill, heal, work; };
    const Use uses[]={{"warrior",true,true,false,false},{"skirmisher",true,true,false,false},{"marksman",true,true,false,false},
        {"mage",true,true,false,false},{"healer",true,false,true,false},{"tank",true,false,true,false},
        {"supporter",true,false,false,false},{"worker",true,false,false,true},{"",true,false,false,false}};
    for(const Use& use:uses)
        check(ItemAdvantages::weaponPowerApplies(use.group,ItemAdvantages::WeaponPowerUse::attack)==use.attack&&
            ItemAdvantages::weaponPowerApplies(use.group,ItemAdvantages::WeaponPowerUse::damageSkill)==use.damageSkill&&
            ItemAdvantages::weaponPowerApplies(use.group,ItemAdvantages::WeaponPowerUse::heal)==use.heal&&
            ItemAdvantages::weaponPowerApplies(use.group,ItemAdvantages::WeaponPowerUse::work)==use.work,"weapon power uses per group");
    check(ItemAdvantages::weaponPowerScalesSkill("tank","BUFF_SELF_Defense")&&ItemAdvantages::weaponPowerScalesSkill("tank","DEFENSE_BOOST")&&
        !ItemAdvantages::weaponPowerScalesSkill("tank","TAUNT")&&ItemAdvantages::weaponPowerScalesSkill("supporter","DEBUFF_Weak")&&
        ItemAdvantages::weaponPowerScalesSkill("supporter","AURA_ALLY_StrengthChange")&&!ItemAdvantages::weaponPowerScalesSkill("supporter","HOLD")&&
        !ItemAdvantages::weaponPowerScalesSkill("healer","BUFF_ALLY_Defense"),"buffs, auras and debuffs scaled, durations not");
    check(ItemAdvantages::scaleRankValue("DEBUFF_Weak","0.954",2)=="0.908"&&ItemAdvantages::scaleRankValue("DEBUFF_Slow","0.75",3)=="0.25"&&
        ItemAdvantages::scaleRankValue("DEBUFF_Slow","0.5",3)=="0"&&ItemAdvantages::scaleRankValue("MARK","1.2",1.5)=="1.3",
        "weaken, slow and mark grow by their share");
    check(wornSword->describeTooltip(&map,&sword,12).find("x1.8")!=std::string::npos,"weapon power shown on the card");
    check(ItemDrops::poorWeapon(sword)->describe(&map,&sword).find("x1.5")!=std::string::npos,"Poor weapon shows its power");
    std::cout<<"weapon advantages: own "<<ownRating<<" other "<<otherRating<<" plain "<<plainRating<<"\n";
}
//! \brief Checks the outfit rule of plan DROP-ITEMS-ROSTER 11.3d with fixed values and a controllable draw source:
//! chance per slot, the quality split within the level limits, the potions per group and level, the main skill tree,
//! the separate rolls of body, potion and inventory slots and the creature's own weapon item.
void checkOutfitRule(GameMap& map,Seat& seat) {
    const double chances[][2]={{1,.31},{10,.40},{20,.50},{30,.60}};
    for(const double* expected:chances) check(std::abs(ItemDrops::outfitSlotChance(static_cast<uint32_t>(expected[0]))-expected[1])<1e-9,"30 percent plus 1 percent per level");
    // Shares of Poor, Common, Rare and Epic; the share a level may not wear is split proportionally
    const double shares[][5]={{1,.631579,.368421,0,0},{9,.594318,.405682,0,0},{10,.449612,.314876,.235511,0},
        {19,.273263,.271300,.455438,0},{20,.22,.232069,.42,.127931},{30,.02,.17,.62,.19}};
    for(const double* expected:shares) {
        const std::array<double,4> actual=ItemDrops::outfitQualityShares(static_cast<uint32_t>(expected[0]));
        for(size_t index=0;index<4;++index) check(std::abs(actual[index]-expected[index+1])<1e-6,"proportional quality split");
    }
    check(ItemDrops::outfitQuality(1,.63)==Quality::poor&&ItemDrops::outfitQuality(1,.64)==Quality::common&&
        ItemDrops::outfitQuality(1,.999)==Quality::common,"level 1 gets Common at most");
    check(ItemDrops::outfitQuality(10,.77)==Quality::rare&&ItemDrops::outfitQuality(19,.999)==Quality::rare&&
        ItemDrops::outfitQuality(20,.999)==Quality::epic,"Rare from level 10, Epic from level 20");
    // Potions: healing or the potion of the group, by level; Lifespring and Thaw from level 15
    check(ItemDrops::outfitPotion("tank",1,.2,.9)=="healing_small"&&ItemDrops::outfitPotion("tank",9,.7,.9)=="strength_small"&&
        ItemDrops::outfitPotion("warrior",10,.7,.9)=="strength_medium"&&ItemDrops::outfitPotion("marksman",19,.7,.9)=="dexterity_medium"&&
        ItemDrops::outfitPotion("skirmisher",20,.7,.9)=="dexterity_large"&&ItemDrops::outfitPotion("healer",10,.7,.9)=="mana_medium"&&
        ItemDrops::outfitPotion("mage",1,.7,.9)=="mana_small"&&ItemDrops::outfitPotion("supporter",20,.2,.9)=="healing_large"&&
        ItemDrops::outfitPotion("worker",1,.7,.9)=="vitality_small","potion per group and size per level");
    check(ItemDrops::outfitPotion("tank",15,.7,.03)=="lifespring"&&ItemDrops::outfitPotion("tank",15,.7,.07)=="thaw"&&
        ItemDrops::outfitPotion("tank",14,.7,.03)=="strength_medium","Lifespring and Thaw from level 15");
    // Main skill tree: most points, the free pre-skill rank not counted; equal trees at random
    const CreatureSkillTree::SkillTreeConfig& tree=ConfigManager::getSingleton().getCreatureSkillTree();
    Creature tank(&map,&seat); tank.mSkillBuild.mRanks["TNK_A1"]=1;
    const std::vector<std::string> paths=tree.getPathNames(tank.getSkillTypeInfo());
    check(paths.size()==4,"a tank has four trees");
    check(ItemDrops::mainSkillPath(tree,tank.getSkillTypeInfo(),tank.mSkillBuild,0.0)==paths[0]&&
        ItemDrops::mainSkillPath(tree,tank.getSkillTypeInfo(),tank.mSkillBuild,.99)==paths[3],"without skill points one of the four trees");
    tank.mSkillBuild.mRanks["TNK_B1"]=1;
    check(ItemDrops::mainSkillPath(tree,tank.getSkillTypeInfo(),tank.mSkillBuild,.99)=="Evader","the tree with the most points");
    // Controlled outfit of an armed Knight at level 1 with one point in Ironclad: every slot filled, body slots
    // head Poor, armour Common, boots, ring empty, weapon Common (own weapon item of the main tree), shield Poor;
    // potion slot healing; inventory slot 1 Common, the rest empty
    Weapon sword,shield; sword.name="BasicSword"; sword.type="sword"; sword.hands=1; shield.name="RustyShield"; shield.type="shield"; shield.hands=1;
    Creature knight(&map,&seat); knight.mWeaponR=&sword; knight.mWeaponL=&shield; knight.mSkillBuild.mRanks["TNK_A1"]=2;
    ScriptedDraws script; script.values={0.0,0.0, 0.0,.9,0.0, .9, .9, 0.0,.9, 0.0,0.0, 0.0,.2,.9, .9, 0.0,.9};
    ItemDrops::outfit(knight,"portal",ItemDrops::DrawSource(std::bind(&ScriptedDraws::draw,&script)));
    check(knight.mEquipment[2].get()!=nullptr&&knight.mEquipment[2]->mDefinitionId=="POOR_Head","Poor head slot is POOR_Head");
    check(knight.mEquipment[3].get()!=nullptr&&knight.mEquipment[3]->mQuality==Quality::common&&
        map.getItemDefinition(knight.mEquipment[3]->mDefinitionId)->getPath()=="Ironclad","armour of the main tree");
    check(knight.mEquipment[4].get()==nullptr&&knight.mEquipment[5].get()==nullptr,"unrolled boots and ring stay empty");
    check(knight.mEquipment[0].get()!=nullptr&&map.getItemDefinition(knight.mEquipment[0]->mDefinitionId)->getCreature()=="Knight",
        "weapon slot gets the creature's own weapon item");
    check(knight.mEquipment[1].get()==nullptr,"Poor shield copy is carried, the own shield stays in the hand");
    check(knight.mPotionSlots.size()==1&&knight.mPotionSlots[0].get()!=nullptr&&knight.mPotionSlots[0]->mPotionId=="healing_small","healing potion slot");
    size_t carried=0; for(const std::unique_ptr<ItemInstance>& item:knight.mInventory) if(item.get()!=nullptr) ++carried;
    check(carried==2,"Poor shield copy and one rolled inventory item");
    // Statistical flows of unarmed tanks: every body slot (4) and inventory slot (4) holds an item with the slot chance,
    // every potion slot of the level a potion; no quality above the level limits
    const double flows[][3]={{1,8*.31,1*.31},{10,8*.40,2*.40},{20,8*.50,3*.50},{30,8*.60,3*.60}};
    for(const double* expected:flows) {
        const uint32_t level=static_cast<uint32_t>(expected[0]); uint32_t items=0,potions=0;
        for(uint32_t roll=0;roll<100000;++roll) {
            Creature arrival(&map,&seat); arrival.mLevel=level; arrival.resizePotionSlots();
            ItemDrops::outfit(arrival,"neutral"); const std::pair<uint32_t,uint32_t> held=heldCounts(arrival); items+=held.first; potions+=held.second;
            for(const std::unique_ptr<ItemInstance>& item:arrival.mEquipment)
                if(item.get()!=nullptr) check(item->getLevelMin(&map)<=level,"body item fits the level");
            for(const std::unique_ptr<ItemInstance>& item:arrival.mInventory)
                if(item.get()!=nullptr&&!item->isGhostGood()) check(item->getLevelMin(&map)<=level,"inventory item fits the level");
        }
        check(std::abs(items/100000.0-expected[1])<.02,"outfit item flow");
        check(std::abs(potions/100000.0-expected[2])<.01,"outfit potion flow");
        std::cout<<"outfit-flow "<<level<<" "<<items<<" "<<potions<<"\n";
    }
}
//! \brief Runs the weapon advantage and the outfit rule checks on the actual catalogue.
int main(int argc,char** argv) { try {
    check(argc==2,"repository argument"); GameMap map; Seat seat; loadCatalogue(argv[1],map);
    checkWeaponAdvantages(map,seat);
    checkOutfitRule(map,seat);
    std::cout<<"weapon advantages and outfit rule passed\n";
} catch(const std::exception& error) { std::cerr<<"FAIL: "<<error.what()<<"\n";return 1; }
}
'''
    compile_and_run("weapon-advantages", catalogue_fixture() + creature_fixture() + checks, optimize=True)


if __name__ == "__main__":
    main()
