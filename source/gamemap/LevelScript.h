/*
 *  Copyright (C) 2011-2016  OpenDungeons Team
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef LEVELSCRIPT_H
#define LEVELSCRIPT_H

#include <cstdint>
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

//! \brief Level scripting: triggers made of conditions and actions, read from the
//! [Triggers] section of a level file. This file only holds the data and the text
//! format. The evaluation on the server is done in LevelScriptRunner.cpp.
//!
//! Section format (one item per line, fields separated by tabs):
//!
//!   [Triggers]
//!   Flag    <name>  <value>                   # initial value of a flag (unset flags are 0)
//!   ObjectiveState <seatId> <id> open|reached|failed   # saved state for an identified objective
//!   FatalShot <creature> <attackingSeat>   # saved lethal projectile awaiting actual death
//!   CrossingProgress <seatId> <creature> <region> <direction> <afterTrigger|-> <lastX> <lastY>   # saved unfinished crossing
//!   VictoryRequest <seatId>                    # saved original victory request waiting for main goals
//!   SpawnObservation <trigger> <actionIndex> <creatureName> <killed 0|1> <deathTempleSeat>   # saved exact spawn/death observation; temple -1 means outside a temple
//!   MinedGold <seatId> <x> <y> <creditedGold>    # sparse actual gold credited from a watched source tile
//!   # Action stonedrop <owner> <identity> [<seat> <destinationX> <destinationY>] drops at actual death.
//!   # Cond deliveredstone <identity> requires the physical item to have been delivered.
//!   # Action stonecreate <x> <y> [<identity> <seat> <destinationX> <destinationY>] creates worker cargo.
//!   # Action stonecreate <x> <y> <identity> <seat> home   # the worker brings it home: to the boss room of the seat
//!   #        (BossRoom line) when the level has one, else to the central tile of the seat's dungeon heart
//!   # Action stonedrop <owner> <identity> <seat> home   # the same destination for a dropped stone
//!   BossRoom <seatId> <x1> <y1> <x2> <y2> [hidden|shared]   # the boss room of the seat (a boss stands in place of
//!                                             # the heart); a stone sent home is delivered to its central tile. Variant A
//!                                             # (hidden, the default; game/BossRules.h): the dungeon heart of the seat
//!                                             # whose centre lies in the room is not shown and cannot be attacked; the
//!                                             # bosses of the seat (Boss 1 in creatures.cfg) stay in the room, their
//!                                             # health is shown in place of the heart's and the heart falls (the level is
//!                                             # lost) with the last of them. Variant shared (wing 3): the heart stands
//!                                             # visible beside the bosses and can be attacked; heart and bosses share one
//!                                             # pool of health shown in place of the heart's, damage to either lowers it
//!                                             # and at zero the heart falls (the level is lost)
//!   Guard   <creatureName> <seatId>           # written by the game: a creature that a guard order made a guard of the
//!                                             # seat (kept after the order ends, for the condition guards cleared)
//!   Stone <creatureName> [<x> <y>]           # legacy carrier and optional last-known drop position
//!   DeathTile <creatureName> <x> <y>           # actual death tile of a named creature watched by killedin
//!   Timer   <name> <running 0|1> <turns>      # written by the game: a timer started by an action, in game turns
//!   FreePossession                            # written by the game: possessions of this level cost no mana
//!   PortalOff <seatId>                        # written by the game: a seat whose portals are switched off
//!   Block   <seatId> <class>                  # written by the game: a creature class that cannot come to the seat
//!   Event   <tag> <eventName> <count>         # written by the game: events of creatures and parties counted so far
//!   Member  <creatureName> <partyTag>         # written by the game: a creature that a spawn action created for a party
//!   Countdown <seconds>                       # written by the game: the HUD countdown set by an action, in level seconds
//!   WaveCountdown <seconds>                   # written by the game: the HUD wave countdown set by an action, in level seconds
//!   TimeLimit <seconds>                       # written by the game: the time limit set by an action, in level seconds (-2: removed)
//!   SlapLimit <count>                         # written by the game: the number of slaps a player may do (action slaplimit)
//!   Slaps   <seatId> <count>                  # written by the game: slaps a player has tried so far
//!   Order   <creatureName> <job> <seatId> <index> <x,y;x,y;...|->   # written by the game: the standing order of a creature (action order), index is the waypoint it walks to
//!   Region  <name> <x1> <y1> <x2> <y2>        # a named rectangle of tiles (placed in the level editor)
//!   BagFound <seatId> <bagName>               # written by the game: the seat took that item bag of the level file
//!   ChestCracked <seatId> <chestName>         # written by the game: a Workshop of the seat opened that chest of the level file
//!   Tutorial <seatId> <shown 0|1> <step> <total> <done 0|1> <continue 0|1> <glow|-> <arrow 0|1> <x> <y> <hintId|-> <voice|-> <text>   # written by the game: the tutorial window of the seat
//!   TutorialArea <seatId> <x1> <y1> <x2> <y2>   # written by the game after the Tutorial line of the seat: the marked tile area of its window
//!   [Trigger]
//!   Name    <name>
//!   Mode    once | repeat <cooldownSeconds>
//!   Cond    time <seconds>                    # at least that many seconds since the level start
//!   Cond    region <seatId> <x1> <y1> <x2> <y2>   # a creature of the seat (-1: any) is in the rectangle
//!   Cond    region <seatId> <regionName>          # the same, with the rectangle of a named region
//!   Cond    region <seatId> <regionName> <op> <count> [<class>]   # number of living creatures (of that class) of the seat in the region
//!   Cond    creatures <seatId> <op> <count> [<class>]   # living creatures of the seat, optionally of one creature class
//!   Cond    event <tag> <eventName> [<op> <count>]   # a creature (its name) or a party (its tag) had that event that many times, default at least once.
//!           # events: killed (dies), incapacitated (dies or is knocked out), attacked (takes damage), slapped, pickedup, imprisoned, tortured,
//!           # afraid (starts to flee), steals (takes gold), claimed (a neutral creature joins a keeper), created (the creature or a member of the party exists; counts them),
//!           # ate (eats a chicken).
//!           # Two more tags: Seat<id> with the event cast:<spellName> (the player cast that spell, spell type names such as callToWar) and the tag Level with the event payday.
//!   Cond    slabs <seatId> <regionName> <kind> <op> <count>   # tiles of the region of that kind: rock (earth wall), path (dug floor), gold, gems, claimed (claimed floor), wall (reinforced wall), water, lava, impenetrable, manawell or a room name; seat -1 any owner, 0 unclaimed
//!   Cond    tagged <seatId> <regionName> <op> <count>   # tiles of the region marked for digging by the seat
//!   Cond    tagged <seatId> <regionName> all            # every diggable tile of the region is marked for digging by the seat (and there is one)
//!   Cond    possessed <seatId> <regionName> [<class>]   # a creature (of that class) that the seat possesses is in the region
//!   Cond    boulder <regionName> <op> <count>   # rolling boulders (from boulder traps) that are inside the region right now
//!   Cond    defeated <seatId>                 # the seat has lost its dungeon (its player is out of the game)
//!   Cond    slaps <seatId> <op> <count>       # slaps the player of the seat has tried to do (a slap that the slap limit refuses counts too)
//!   Cond    furniture <seatId> <roomName> <op> <count>   # furniture objects (bookcases, beds, ...) in the rooms of that type of the seat
//!   Cond    breached <seatId>                 # a creature of a seat that is not allied with the seat stands on tiles that the seat has claimed (inside the dungeon)
//!   Cond    owns <seatId> <creatureName>      # the creature with that name is alive and belongs to the seat
//!   Cond    held <seatId> <creatureName>      # alive and converted or held captive by this seat; another jailer takes precedence
//!   Cond    portal <seatId> on | off          # the portals of the seat attract creatures (on) or are switched off (off) by an action portal
//!   Cond    alive <creatureName> [1 | 0]      # the creature with that name is alive, whatever its seat (0: it is dead or not there)
//!   Cond    reached <creatureName> region <regionName>   # the living creature with that name stands inside the region (also a creature that carries a portal stone)
//!   Cond    reached <creatureName> heart <seatId>        # the living creature with that name stands on the dungeon heart room of the seat
//!   Cond    carryingstone <creatureName>        # the named creature still carries an attached portal stone
//!   Cond    stone <regionName> <op> <count>   # portal stones lying on the ground inside the region (see stonecreate, stoneattach)
//!   Cond    health <creatureName> <op> <percent>   # health of that living creature in percent of its maximum
//!   Cond    spell <seatId> <skillName>        # the seat has the spell (or any other skill) researched
//!   Cond    built <seatId> <trapName> <op> <count>   # tiles of traps or doors of that type (Cannon, DoorSteel, ...) of the seat; trapName any counts all
//!           # placed traps count at once (also before a worker brought the crafted trap); trapName may also be
//!           # trap (every trap that is not a door), door (every door) or a comma list such as Alarm,DoorBarricade
//!   Cond    researched <seatId> <kinds> <op> <count>   # researched skills of the seat (also those the level file
//!           # gives): kinds any, trap (traps that are not doors or tools), door, room, spell or a comma list of
//!           # skill names such as trapGas,trapBoulder
//!   Cond    brewed <seatId> <op> <count> [<potionId>]   # potions (of that recipe) brewed by the Alchemy Labs of the seat since the level start
//!   Cond    herb seen <seatId> <herbId> | any   # a herb bundle (of that herb) lies on open ground the seat sees now
//!   Cond    roomseen <seatId> <roomName> <op> <count> [<regionName>]   # rooms of that type of any owner (the seat's own
//!           # too) that the seat sees a tile of now, optionally only rooms with a tile in the region
//!   Cond    roomtiles <seatId> <roomName> <op> <count>   # tiles of all rooms of that type of the seat
//!   Cond    roomsize <seatId> <roomName> <op> <count>    # tiles of the largest room of that type of the seat
//!   Cond    room <seatId> <roomName> <count>  # seat owns at least count rooms of that type
//!   Cond    gold <seatId> >= | <= <amount>    # gold of the seat
//!   Cond    mana <seatId> >= | <= <amount>    # mana of the seat
//!   Cond    kills <seatId> >= | <= <count>    # creatures the seat has killed
//!   Cond    mined <seatId> >= | <= <amount>   # gold the seat has mined
//!   Cond    happy <seatId> >= | <= <count>   # creatures of the seat that are happy
//!   Cond    angry <seatId> >= | <= <count>   # creatures of the seat that are angry or furious
//!   Cond    atlevel <seatId> <level> >= | <= <count> [<class>]   # creatures of the seat (of that class) of that level or higher
//!   Cond    lost <seatId> >= | <= <count>    # creatures of the seat that died
//!   Cond    pickedup <seatId> >= | <= <count>   # times a creature of the seat was picked up with the hand
//!   Cond    dropped <seatId> >= | <= <count>    # times a creature of the seat was dropped from the hand
//!   Cond    slapped <seatId> >= | <= <count>    # times a creature of the seat was slapped
//!   Cond    claimed <seatId> <regionName> <count> | all   # tiles of the region claimed by the seat
//!   Cond    goal <seatId> <goalName>          # seat completed a goal with that name
//!   Cond    goalmet <seatId> <goalName> [arguments] # a registered goal is met now; optional exact arguments identify a chain stage
//!   Cond    objective <seatId> <id> open|reached|failed   # exact state of an identified objective
//!   Cond    trigger <name> [0|1]             # existing trigger has (1, default) or has not (0) fired
//!   Cond    trapgone <name>                  # a trap originally declared by the level no longer exists
//!   Cond    spawncleared <trigger> <actionIndex> [atheart <seatId>]   # every actual spawn instance was killed, optionally on the seat's exact temple tiles
//!   Cond    minedregion <seatId> <region> <op> <goldAmount>   # actual credited mining gold from tiles of that region
//!   Cond    killedin <creatureName> <region>   # actual recorded death position is within that region
//!   Cond    groundconnected <seatId> <x1> <y1> <x2> <y2>   # actual dry worker-walkable connection; never assumes digging
//!   Cond    roomclaimed <seatId> <x1> <y1> <x2> <y2>   # every fixed footprint tile is open, fully claimed and in a room owned by the seat
//!   Cond    shotkilled <attackingSeat> <creature>   # actual death from a creature projectile; lethal KO alone is not death
//!   Cond    attackedregion <attackingSeat> <targetSeat> <region>   # positive hostile creature damage inside the region
//!   Cond    crossed <seatId> <region> north|south|east|west [after <trigger>]   # one living creature walks from entry bank across the whole region to the opposite bank
//!   Cond    groundclaimed <seatId> <x1> <y1> <x2> <y2>   # fixed floor footprint fully claimed; no room construction required
//!           # Region/creatures class filters also accept @fighters to exclude workers.
//!   Cond    creaturesatheart <seatId> <op> <count>   # own living creatures on tiles of the seat's dungeon temple
//!   Cond    flag <name> <value>               # flag has exactly that value
//!   Cond    flag <name> <op> <value>          # op is == != < <= > >=; value may be @<otherFlag>
//!   Cond    timer <name> <op> <seconds>       # a timer started by "Action timer" has run that long (a timer that was never started counts 0)
//!   Cond    camera <seatId> moved | zoomed | turned   # the player of the seat moved, zoomed or turned the camera (counted once the client reports it)
//!   Cond    buildmenu <seatId> open           # the player of the seat opened the build panel of the HUD
//!   Cond    tutorialcontinue <seatId> <step|hintId>   # the player of the seat pressed "Continue" of that step or hint of the tutorial window
//!   Cond    ate <seatId> <op> <count> [<class>]   # meals (chickens) eaten by creatures of the seat (of that class) since the level start
//!   Cond    lootbag seen <seatId> <bagName> | any   # that item bag (any item bag) lies on open ground the seat sees now
//!   Cond    lootbag found <seatId> <bagName> | any   # the seat took that item bag of the level file (any of them): picked up with the hand, carried by a worker or taken by a creature
//!   Cond    chest seen <seatId> <chestName> | any   # that chest (any chest: an item gift box) lies on open ground the seat sees now
//!   Cond    chest cracked <seatId> <chestName> | any | all   # a Workshop of the seat opened that chest of the level file (any of them; all: every chest of the level file, at least one)
//!   Cond    trapfired <seatId> <op> <count>   # shots of the traps of the seat (0: the traps that belong to no keeper); doors do not count
//!   Cond    trapfired any                     # a trap that belongs to no keeper fired (the same as trapfired 0 >= 1)
//!   Cond    skeletons <seatId> <op> <count>   # Skeletons the Prisons of the seat raised from their prisoners since the level start
//!   Cond    ectoplasm pressed <seatId> <op> <count>   # ectoplasm the Ghost Rooms of the seat pressed since the level start
//!   Cond    ectoplasm stolen <seatId> <op> <count>    # ectoplasm of the seat that raid members picked up since the level start
//!   Cond    ectoplasm carriedoff <seatId> <op> <count>   # ectoplasm of the seat that raid members carried off through the gate (lost for good)
//!   Cond    turned <seatId> <op> <count> [hero]   # captured creatures (with hero: only the heroes among them) that changed to the seat in its Torture Chambers since the level start
//!   Cond    guards cleared <seatId>           # the level gave guard orders to creatures of the seat (-1: any seat) and none of these guards stands any more: each is dead, gone, imprisoned or belongs to another seat
//!   Cond    raid <state> [<raidGroupId>]       # the raid of the [Raid] section (whole raid, or one raid group): arrived (every group came through the gate), defeated (every group came and no member stands any more: dead, imprisoned or won over, and no leader escaped), escaped (a raid leader got out through the gate; the level is already lost), fleeing (a raid leader runs to the gate), open (the gate is open)
//!
//! Every comparison of a number accepts the operators >= <= == != > < (the older conditions
//! only had >= and <=).
//! The <text> of message, objective, hint and of the objective actions (the rest of the line) is either written out
//! or a reference @<key> to a text of the language files; the level keeps the reference, and the client shows the
//! text of its own language (see LevelText.h).
//!   Action  message <seatId> <text>           # seat -1: every human player
//!   Action  objective <seatId> <text>
//!   Action  hint <seatId> <text>             # advice with no ID, state or completion tick
//!   Action  objectiveid <seatId> <id> <text>   # tracked objective, initially open; legacy objective stays valid
//!   Action  mainobjectiveid <seatId> <id> <text>   # required goal; every declared main goal gates victory
//!           # Use repeat 0 completion observers: main states are reevaluated each turn before victory.
//!   Action  optionalobjectiveid <seatId> <id> <text>   # optional goal; never blocks victory
//!   Action  conditionalobjectiveid <seatId> <id> <text>   # required only after its declaration trigger fires
//!   Action  objectivestate <seatId> <id> reached|failed   # individual state, shared by the list and victory gate
//!   Action  spawn <seatId> <x> <y> <targetSeatId> [party=<tag>] <class:level>[@<name>] [...]   # the tag names the group for event conditions, a name is the creature name (if no creature has it)
//!   Action  gold <seatId> <amount>
//!   Action  setflag <name> <value>
//!   Action  addflag <name> <delta>            # adds to the flag (a negative value subtracts)
//!   Action  keydoor <doorName> <locked|open> # mission lock; open only after the matching delivery
//!   Action  terrain <x1> <y1> <x2> <y2> <kind> [<seatId>]   # changes the tiles of the rectangle: rock, path, gold, gems, claimed, wall (claimed by the seat), water, lava, impenetrable, manawell (open ground that gives its claiming seat mana; with a seat it starts claimed, path removes it)
//!   Action  portal <seatId> on | off          # the portals of the seat do (not) attract creatures
//!   Action  available <seatId> <class> 1 | 0  # a creature class can (not) come to the dungeon of the seat
//!   Action  possess <creatureName>           # the human player takes the creature over (possession). From then on every possession of the level is free (no mana drain), the level is a possession level
//!   Action  remove <creatureName>             # the creature leaves the map
//!   Action  alliance <seatA> <seatB> make | break   # the seats become allies (they join one team) or the seat leaves its team
//!   Action  generate <seatId> <class:level>   # a creature comes through a portal of the seat now
//!   Action  timer <name> [<seconds>]          # starts (or restarts) the timer at that value, 0 if it is left out
//!   Action  order <job> <seatId> <x,y;x,y;...|-> <name> [<name> ...]   # standing order for creatures (names or party tags): job killplayer (go to the dungeon of the seat and fight), goto (walk the waypoints, then wait), killcreatures (hunt the creatures of the seat, -1: of any other seat), wait (stand still), stealgold (go to the treasury of the seat and take its gold), guard (stay at the post, the first waypoint or with - the tile the creature stands on when the order is given; it fights the enemies it sees and walks back to the post afterwards, e.g. the neutral Gnomes that guard a portal; the seat is the side it guards for, -1 its own seat, and a guard won over by another seat stops guarding)
//!   Action  speed <run|walk> <name> [<name> ...]   # the creatures (names or party tags) run or walk again
//!   Action  roomowner <x> <y> <seatId>        # the room that covers the tile belongs to the seat from now on
//!   Action  slaplimit <count>                 # the players may only slap that many times (a slap beyond the limit does nothing)
//!   Action  win <seatId>                      # seat -1: every human player
//!   Action  lose <seatId>
//!   Action  reveal <seatId> <regionName>      # the tiles of the region stay visible to the seat
//!   Action  make <seatId> <skillName>         # room, trap, door or spell becomes available (skill type name such as roomHatchery); seat -1: every human player
//!   Action  countdown <seconds>               # shows a countdown on the HUD that ends without a defeat (0 removes it); a running time limit is shown instead of it
//!   Action  wavecountdown <seconds>           # shows "Next wave in mm:ss" on the HUD, beside the other countdown; it has no effect when it ends (0 removes it)
//!   Action  timelimit <seconds>               # the level is lost for every keeper when that many seconds have passed from now (0: removes any time limit); the remaining time is shown on the HUD
//!   Action  golfball <seatId> <x> <y>         # a boulder lies on the tile; the seat rolls it by slapping it. A region named by a "boulder" condition is a hole: the ball stops in it
//!   Action  stonecreate <x> <y>                 # a portal stone lies on the tile
//!   Action  stoneattach <creatureName>          # the creature carries a portal stone; it drops where the creature dies
//!   Action  keepminion <seatId>              # former campaign kept minion: still read for older files, it has no effect (every campaign level starts fresh)
//!   Action  terrain <x1> <y1> <x2> <y2> bridge <seatId>   # also: a wooden bridge of the seat over lava or water
//!   Action  discover <levelFile>              # campaign: reveals a bonus level (campaign name of the level as in the Package.cfg of its wing package); counts only in the first story level of the bonus level's wing
//!   Action  shard                             # campaign: the Heartstone shard of the level that is played is found (counts only in a level with Shard=1 in its Package.cfg, once)
//!   Action  raidmember <raidGroupId> <template|-> <name> [<name> ...]   # the creatures (names or party tags of a hero seat) belong to the raid group (1 or more); a raid group is always a combat group (a member won over by a keeper leaves the raid). With a template name (e.g. Guardian) they follow that skill template for good, with - they choose their template themselves
//!   Action  raidleader <raidGroupId> <creatureName>   # the creature is the named leader of the raid group and leads it as long as he lives
//!           # The same registry can be written in the [CombatGroups] section of the level file: RaidGroup <raidGroupId> <leaderName> and RaidMember <creatureName> <raidGroupId> <template|->
//!   Action  raidopen                          # the Moreya gate opens now, as when the attacked keeper opens it early with the button of the HUD: the first raid group comes at once (only while the gate is closed)
//!   Action  raidcountdown <seconds>           # the next raid group of the [Raid] section comes in that many seconds (the HUD countdown shows them)
//!   Action  tutorialstep <seatId> <step> [continue] [arrow=<x>,<y>] [area=<x1>,<y1>,<x2>,<y2>] [glow=<button>] <text>   # the tutorial window (top centre) shows
//!           # step <step> (of the highest step of the script) with the text; continue adds the "Continue" button (Cond
//!           # tutorialcontinue), arrow points at that map tile, area draws an outlined and hatched rectangle over the
//!           # tiles x1,y1 to x2,y2 (both corners included) that the player has to mark, glow puts a glowing frame around
//!           # that HUD button (buildmenu, research, spells, or the name of a window of the HUD sheet). Arrow and area may
//!           # be given together. The keeper voice reads the text when a recording of its text key exists (see
//!           # sound/CampaignVoice.h).
//!   Action  tutorialtick <seatId> <step>      # the step is done: it gets its green tick (the next step follows with its own action)
//!   Action  tutorialhint <seatId> <hintId> [continue] [arrow=<x>,<y>] [area=<x1>,<y1>,<x2>,<y2>] [glow=<button>] [voice=<line>] <text>   # the tutorial window shows
//!           # a hint (no step number); arrow, area and glow as for tutorialstep; voice= plays an existing keeper line instead of the recording of the text key
//!           # (K08 the fleeing leader, K41 a new spell, or a keeper family "Keeper/...")
//!   Action  tutorialhintclose <seatId> <hintId>   # the hint is done: its green tick, then the window closes (only if that hint is shown)//!   State   <timesFired> <lastFiredTurn>      # written by the game, only needed in savegames
//!   [/Trigger]
//!   [/Triggers]
//!
//! Story recipes made of the items above (no extra vocabulary needed):
//!   escape / intercepted: Cond reached <name> region <exit> (escaped), Cond event <name> killed (intercepted), Cond alive <name> 0
//!   portal stone brought home: Action stoneattach <name>, then Cond reached <name> heart <seatId>, then Action discover <levelFile>
//!   hidden stone brought home by a worker: Action stonecreate <x> <y> <identity> <seatId> home, then Cond deliveredstone
//!   <identity>, then Action discover <levelFile> (to the boss room of a BossRoom line, else to the heart)
//!   Heartstone shard brought home: Action stoneattach <name> (or stonecreate), then Cond reached <name> heart <seatId>, then Action shard
//!   open or close a passage: Action terrain <x1> <y1> <x2> <y2> path | rock | water | lava (a single tile: both corners equal)
//!   win by destroying a heart: Cond defeated <seatId>, then Action win -1
//!   change sides: Action alliance <seatA> <seatB> make | break (takes effect at once for the AI and for fights)
//!   raid victory: a main goal (mainobjectiveid) for the raid, Cond raid defeated -> Action objectivestate <seat> <id> reached, and Action win when the main goals are met (the escape of a raid leader loses the level by itself)
//!
//! The raid of a story level is level data, the [Raid] section after the [CombatGroups] section (see RaidManager):
//!   [Raid]
//!   Gate    <x> <y> <rotationDegrees>          # the tile of the Moreya gate: the central tile of a hero portal room of the raid seat, which then shows the gate model (front towards -y at rotation 0); unclaimable and indestructible like every hero portal
//!   Seats   <raidSeatId> <targetSeatId>        # the hero seat of the raid and the keeper whose dungeon heart it attacks and who may open the gate early
//!   Countdown <normal|-> <hard|-> <hell|->     # level start to the first raid group on the campaign difficulty Normal (also outside the campaign), Hard and Hell (- : RaidCountdownSeconds of global.cfg; a single value applies to all three). On Easy and Medium no countdown runs: every raid group waits behind the closed gate until the attacked keeper opens it, and the gate closes again behind a group while another one waits
//!   Interval <seconds|->                       # between two raid groups on Normal, Hard and Hell (- : RaidWaveIntervalSeconds)
//!   EscapeShare <share|->                      # fallen share of his group before a leader flees to the gate (- : RaidLeaderEscapeShare)
//!   Group   <raidGroupId> <leaderName|->        # a raid group, in the order of arrival; the leader is one of its members (by name)
//!   Member  <raidGroupId> <class> <level> <name|-> <template|->   # one member with its fixed skill template (- : it chooses itself)
//!   State / Arrived / Plundered                # written by the game in saved games: the countdown (or that the groups wait for the keeper), the arrived groups with their members and leader state, the rooms each member plundered
//!   Follower / Escaped / Loot                  # written by the game in saved games: the members that follow their fleeing leader to the gate, the members that escaped through it, the item bags fallen keeper creatures dropped that the raid may loot
//!   [/Raid]
//!   The members of a raid group belong to the party Raid<raidGroupId> (for event conditions such as Cond event Raid1 killed).
//!   When a leader flees, the standing members of his group follow him to the gate; a member that escapes through it
//!   counts as defeated and takes its gold and items along, only a leader's escape loses the level.
//!
//! All the conditions of a trigger must be true at the same time. A trigger that is
//! not repeatable fires once. A repeatable one fires again once the cooldown elapsed
//! and the conditions are (still) true.

//! How a number of a condition is compared with the value of the game
enum class LevelScriptCompare
{
    atLeast,
    atMost,
    equal,
    notEqual,
    greater,
    less
};

//! True if value op reference holds
bool levelScriptCompare(int64_t value, LevelScriptCompare op, int64_t reference);

//! \brief Tests living conversion or captivity, with the current jailer taking precedence over ownership.
//! \param prisonSeat Current jailer, or -1 when not captive. Missing owners use -1.
//! \return True only when alive and effectively held by the requested positive seat.
bool levelScriptCreatureHeld(int32_t requestedSeat, int32_t creatureSeat, int32_t prisonSeat, bool alive);

//! \brief True while a guard of the level stands: the creature exists, lives, is not imprisoned and still belongs to the
//! seat it guards for (condition guards cleared).
//! \param exists True if the creature is on the map or held in a hand.
//! \param alive True if the creature lives (a knocked out creature lives).
//! \param imprisoned True if a Prison holds it.
//! \param seatNow The seat of the creature now, -1 if it has none.
//! \param guardSeat The seat it guards for.
bool levelScriptGuardStands(bool exists, bool alive, bool imprisoned, int32_t seatNow, int32_t guardSeat);

//! The text form of the operator (>=, <=, ==, !=, >, <)
const char* levelScriptCompareToken(LevelScriptCompare op);

//! Reads an operator, false if the text is none of them
bool levelScriptParseCompare(const std::string& token, LevelScriptCompare& op);

//! \brief The destination coordinate of a stone that a worker brings home (to the boss room or the heart of its seat)
//! instead of to a fixed tile (Action stonecreate ... home).
const int32_t LEVEL_SCRIPT_STONE_HOME = -1;

//! \brief True if the trap or door matches the kinds of a built condition: any, trap (not a door), door, or a comma
//! list of trap names and of the words trap and door.
//! \param kinds The kinds as written in the condition.
//! \param trapName The name of the trap type (Cannon, DoorWooden, ...).
//! \param isDoor True for a door.
bool levelScriptTrapMatches(const std::string& kinds, const std::string& trapName, bool isDoor);

//! \brief True if the skill matches the kinds of a researched condition: any, trap (a trap that is not a door and not
//! the tools of the workshop), door, room, spell, or a comma list of skill names and of these words.
//! \param kinds The kinds as written in the condition.
//! \param skillName The skill type name as in the level files (trapSpike, roomWorkshop, spellCreatureHaste, ...).
bool levelScriptSkillMatches(const std::string& kinds, const std::string& skillName);

//! \brief The kinds of conditions a trigger can test (see the format above).
enum class LevelScriptConditionType
{
    time,
    region,
    creatures,
    room,
    goal,
    flag,
    gold,
    mana,
    kills,
    goldMined,
    claimed,
    happyCreatures,
    angryCreatures,
    creaturesAtLevel,
    creaturesLost,
    creaturesPickedUp,
    creaturesDropped,
    creaturesSlapped,
    timer,
    seatDefeated,
    ownsCreature,
    creatureHealth,
    spellKnown,
    trapsBuilt,
    roomTiles,
    largestRoom,
    creatureEvent,
    tileKinds,
    tilesTagged,
    possessedInRegion,
    boulderInRegion,
    playerSlaps,
    roomFurniture,
    dungeonBreached,
    portalActive,
    creatureAlive,
    creatureReached,
    stoneInRegion,
    objectiveState,
    goalMet,
    creaturesAtHeart,
    triggerFired,
    trapGone,
    spawnCleared,
    minedInRegion,
    killedInRegion,
    groundConnected,
    roomFootprintClaimed,
    groundFootprintClaimed,
    carryingStone,
    crossedRegion,
    attackedRegion,
    shotKilled,
    heldCreature,
    deliveredStone,
    raidState,
    cameraUsed,
    menuOpened,
    tutorialContinued,
    creaturesAte,
    bagSeen,
    bagFound,
    trapFired,
    chestSeen,
    chestCracked,
    potionsBrewed,
    skillsResearched,
    herbSeen,
    roomSeen,
    prisonSkeletons,
    ectoplasmPressed,
    ectoplasmStolen,
    ectoplasmCarriedOff,
    prisonersTurned,
    guardsCleared
};

//! \brief Distinguishes legacy descriptions, required goals, optional goals and goals activated by discovery.
enum class LevelScriptObjectiveGroup
{
    legacy,
    main,
    optional,
    conditionalMain
};

//! \brief Explicit state shared by goal presentation and required-goal victory checks.
enum class LevelScriptObjectiveState
{
    open,
    reached,
    failed
};

//! \brief Returns the stable stream and display spelling of an objective state.
const char* levelScriptObjectiveStateName(LevelScriptObjectiveState state);

//! \brief The kinds of actions a trigger can run (see the format above).
enum class LevelScriptActionType
{
    message,
    objective,
    spawn,
    gold,
    setFlag,
    addFlag,
    win,
    lose,
    reveal,
    discoverLevel,
    make,
    timeLimit,
    countdown,
    waveCountdown,
    startTimer,
    alterTerrain,
    portalStatus,
    creatureAvailable,
    removeCreature,
    alliance,
    generateCreature,
    possessCreature,
    creatureOrder,
    creatureSpeed,
    roomOwner,
    slapLimit,
    golfBall,
    stoneCreate,
    stoneAttach,
    stoneDrop,
    keepMinion,
    objectiveState,
    hint,
    keyDoor,
    raidMember,
    raidLeader,
    findShard,
    raidOpen,
    raidCountdown,
    tutorialStep,
    tutorialTick,
    tutorialHint,
    tutorialHintClose
};

//! \brief One condition of a trigger. The fields that are used depend on the type.
struct LevelScriptCondition
{
    //! \brief Creates a time condition with every value zero or "any seat".
    LevelScriptCondition() :
        mType(LevelScriptConditionType::time),
        mSeatId(-1),
        mX1(0),
        mY1(0),
        mX2(0),
        mY2(0),
        mAtLeast(true),
        mCompare(LevelScriptCompare::atLeast),
        mNumber(0)
    {}

    LevelScriptConditionType mType;
    int32_t mSeatId;
    int32_t mX1;
    int32_t mY1;
    int32_t mX2;
    int32_t mY2;
    //! \brief For the conditions that compare a number: true for >=, false for <=
    bool mAtLeast;
    //! The same comparison with all the operators (mAtLeast is true when it is atLeast)
    LevelScriptCompare mCompare;
    //! \brief Seconds (time), count (creatures, room, claimed, -1 for all of the region),
    //! amount (gold, mana, goldMined), count (kills and the creature conditions), value (flag),
    //! or the exact LevelScriptObjectiveState value (objectiveState), or the raid group (raidState, 0: the whole raid).
    int64_t mNumber;
    //! \brief Room name (room), goal name (goal/goalMet), objective ID (objectiveState),
    //! trigger name (triggerFired), flag name (flag), the state word (raidState) or, for region, the
    //! name of a region of the script (empty when the rectangle is given by mX1 to mY2); the kinds of a built or
    //! researched condition, the herb of herb seen, the room name of roomseen
    std::string mName;
    //! The flag a flag condition compares with (empty when it compares with mNumber), or the creature class
    //! that a creatures or region condition counts (empty: every creature); the potion of brewed, the region of
    //! roomseen (empty: none)
    std::string mName2;
    //! A crossing is observed only after this trigger fired; empty means no ordering prerequisite.
    std::string mAfterTrigger;
};

//! \brief One script action, with an optional stable ID for objective descriptions and state updates.
struct LevelScriptAction
{
    //! \brief Creates a legacy-compatible action with no required-goal classification.
    LevelScriptAction() :
        mType(LevelScriptActionType::message),
        mSeatId(-1),
        mX(0),
        mY(0),
        mX2(0),
        mY2(0),
        mTargetSeatId(-1),
        mNumber(0),
        mObjectiveGroup(LevelScriptObjectiveGroup::legacy),
        mArea(false),
        mAreaX1(0),
        mAreaY1(0),
        mAreaX2(0),
        mAreaY2(0)
    {}

    LevelScriptActionType mType;
    int32_t mSeatId;
    //! \brief spawn, golfball, stonecreate, roomowner: the tile; tutorialStep, tutorialHint: the tile of the arrow
    int32_t mX;
    int32_t mY;
    //! \brief terrain: second corner of the rectangle; tutorialStep, tutorialHint: mX2 1 when the arrow is shown, mY2 1
    //! for the "Continue" button
    int32_t mX2;
    int32_t mY2;
    //! \brief spawn: seat whose dungeon the spawned group attacks (-1: none)
    int32_t mTargetSeatId;
    //! \brief Gold amount (gold), flag value (setflag), amount added to a flag (addflag) or
    //! seconds (timeLimit, raidCountdown), or the LevelScriptObjectiveState value (objectiveState), or the raid group
    //! (raidMember, raidLeader), or the step (tutorialStep, tutorialTick)
    int64_t mNumber;
    //! \brief Message text (message, objective, hint, tutorialStep, tutorialHint), flag name (setflag), region name
    //! (reveal), level file (discoverLevel) or skill type name (make), fixed template (raidMember, empty for none)
    //! or leader name (raidLeader)
    std::string mText;
    //! \brief Required, optional or legacy classification of an objective description.
    LevelScriptObjectiveGroup mObjectiveGroup;
    //! \brief Stable objective ID; empty for legacy objective text without individual tracking. tutorialHint,
    //! tutorialHintClose: the ID of the hint.
    std::string mObjectiveId;
    //! \brief spawn: creature class name and level
    std::vector<std::pair<std::string, uint32_t> > mCreatures;
    //! \brief spawn: name of each creature of mCreatures (empty: the game chooses one); order, speed and
    //! raidMember: the creature names or party tags
    std::vector<std::string> mCreatureNames;
    //! \brief spawn: tag of the party the created creatures belong to (empty: none); tutorialhint: the keeper line
    //! family given with voice= (empty: the recording of the text key)
    std::string mParty;
    //! \brief order: the waypoints (tile coordinates) of a goto order
    std::vector<std::pair<int32_t, int32_t> > mWaypoints;
    //! \brief tutorialStep, tutorialHint: the HUD button with the glowing frame (glow=), empty for none
    std::string mGlow;
    //! \brief tutorialStep, tutorialHint: true when the tile area mAreaX1, mAreaY1 to mAreaX2, mAreaY2 (both corners
    //! included, mAreaX1 <= mAreaX2 and mAreaY1 <= mAreaY2) is drawn as the area to mark (area=)
    bool mArea;
    int32_t mAreaX1;
    int32_t mAreaY1;
    int32_t mAreaX2;
    int32_t mAreaY2;
};

//! \brief A named rectangle of tiles, both corners included. The level editor places them
//! and the conditions and actions of the triggers refer to them by name.
struct LevelScriptRegion
{
    //! \brief Creates a region with all corners at tile 0,0.
    LevelScriptRegion() :
        mX1(0),
        mY1(0),
        mX2(0),
        mY2(0)
    {}

    //! \brief Creates a region with that name between the two corners (any order).
    LevelScriptRegion(const std::string& name, int32_t x1, int32_t y1, int32_t x2, int32_t y2) :
        mName(name),
        mX1(x1),
        mY1(y1),
        mX2(x2),
        mY2(y2)
    {}

    //! \brief True if the tile is inside the rectangle, whatever the order of the corners
    bool contains(int32_t x, int32_t y) const;

    std::string mName;
    int32_t mX1;
    int32_t mY1;
    int32_t mX2;
    int32_t mY2;
};

//! \brief A trigger: conditions that must all hold, the actions to run then and how often it may fire.
struct LevelScriptTrigger
{
    //! \brief Creates a trigger that fires once and has not fired yet.
    LevelScriptTrigger() :
        mRepeat(false),
        mCooldownSeconds(0),
        mTimesFired(0),
        mLastFiredTurn(-1)
    {}

    std::string mName;
    bool mRepeat;
    int64_t mCooldownSeconds;
    std::vector<LevelScriptCondition> mConditions;
    std::vector<LevelScriptAction> mActions;
    //! \brief Runtime state, saved with the game
    uint32_t mTimesFired;
    int64_t mLastFiredTurn;
};

//! \brief The standing order of a creature, given by an order action (the AI of the creature carries it out)
struct LevelScriptOrder
{
    //! \brief Creates an empty order: no seat set (-1) and index 0.
    LevelScriptOrder() :
        mSeatId(-1),
        mIndex(0)
    {}

    //! killplayer, goto, killcreatures, wait or stealgold
    std::string mJob;
    //! The seat that is attacked, hunted or robbed (-1: none)
    int32_t mSeatId;
    //! goto: the tiles to walk to, one after the other
    std::vector<std::pair<int32_t, int32_t> > mWaypoints;
    //! goto: the waypoint the creature walks to now
    uint32_t mIndex;
};

//! A timer that an action started: it counts game turns while it runs
struct LevelScriptTimer
{
    //! \brief Creates a timer that is stopped and at turn 0.
    LevelScriptTimer() :
        mRunning(false),
        mTurns(0)
    {}

    bool mRunning;
    int64_t mTurns;
};

//! \brief Saved identity and death location of one actual instance created by a script spawn action.
struct LevelScriptSpawnObservation
{
    //! \brief Initializes an alive spawn observation without attributing a death location.
    LevelScriptSpawnObservation() : mActionIndex(0), mKilled(false), mDeathTempleSeat(-1) {}
    std::string mTrigger;
    int64_t mActionIndex;
    std::string mCreatureName;
    bool mKilled;
    int32_t mDeathTempleSeat;
};

//! \brief One unfinished, same-creature crossing, saved so a load cannot replace it with another visitor.
struct LevelScriptCrossingProgress
{
    //! \brief Creates an unassigned crossing candidate.
    LevelScriptCrossingProgress() : mSeatId(-1), mX(0), mY(0) {}
    int32_t mSeatId;
    std::string mCreature;
    std::string mRegion;
    std::string mDirection;
    std::string mAfterTrigger;
    int32_t mX;
    int32_t mY;
};

//! \brief What the tutorial window of one seat shows: a step or a hint, its text, the glowing HUD button, the arrow
//! over a map tile and the tile area to mark. The server keeps it (saved with the game) and sends it to the player of
//! the seat when it changes.
struct LevelScriptTutorialState
{
    //! \brief Creates a closed window without glow, arrow and area.
    LevelScriptTutorialState() :
        mShown(false),
        mStep(0),
        mTotal(0),
        mDone(false),
        mContinue(false),
        mArrow(false),
        mArrowX(0),
        mArrowY(0),
        mArea(false),
        mAreaX1(0),
        mAreaY1(0),
        mAreaX2(0),
        mAreaY2(0)
    {}

    //! \brief True when both states show the same window.
    bool operator==(const LevelScriptTutorialState& other) const;

    //! True while the window is open
    bool mShown;
    //! The step shown (1 to mTotal), 0 for a hint
    int64_t mStep;
    //! The number of steps of the tutorial (the highest step of the script), 0 for a hint
    int64_t mTotal;
    //! True once the step or hint shown is done: it shows its green tick
    bool mDone;
    //! True if the step waits for the "Continue" button
    bool mContinue;
    //! The ID of the hint shown, empty for a step
    std::string mHintId;
    //! The keeper line family to play instead of the recording of the text key, empty for none
    std::string mVoice;
    //! The text (plain or a reference @<key> to the language files)
    std::string mText;
    //! The HUD button with the glowing frame, empty for none
    std::string mGlow;
    //! True if the arrow stands over the tile mArrowX, mArrowY
    bool mArrow;
    int32_t mArrowX;
    int32_t mArrowY;
    //! True if the tiles mAreaX1, mAreaY1 to mAreaX2, mAreaY2 (both corners included) are drawn as the area to mark
    bool mArea;
    int32_t mAreaX1;
    int32_t mAreaY1;
    int32_t mAreaX2;
    int32_t mAreaY2;
};

//! \brief Holds trigger definitions and saved runtime state, including identified objective states.
class LevelScript
{
public:
    //! \brief Creates an empty script with no movement observers or active runtime state.
    LevelScript() :
        mHasCrossingObservers(false),
        mHasShotObservers(false),
        mFreePossession(false),
        mWatchedValid(false),
        mTimeLimitSeconds(TIME_LIMIT_NOT_SET),
        mCountdownSeconds(COUNTDOWN_NOT_SET),
        mWaveCountdownSeconds(COUNTDOWN_NOT_SET),
        mSlapLimit(-1)
    {}

    //! \brief Reads definitions and saved state, including optional stone positions and the boss rooms, after [Triggers]
    //! through [/Triggers]. Returns false on a malformed section. Existing content is replaced.
    bool importFromStream(std::istream& is);

    //! \brief Writes definitions and saved state, including known stone positions, the boss rooms and both section tags.
    void exportToStream(std::ostream& os) const;

    //! \brief Removes all trigger definitions and their saved runtime state.
    void clear();

    //! \brief Returns the explicitly recorded state; an untouched identified objective is open.
    LevelScriptObjectiveState getObjectiveState(int32_t seatId, const std::string& id) const;

    //! \brief True when all declared required goals of this seat are reached; optional goals never block.
    //! Conditional required goals apply only after their declaration trigger fires; legacy maps retain their rules.
    bool areMainObjectivesReached(int32_t seatId) const;

    //! \brief True if this seat uses the explicit main-goal model rather than legacy victory rules.
    bool hasMainObjectives(int32_t seatId) const;

    //! \brief Reopens nonfailed main goals before their per-turn observers reevaluate current requirements.
    void refreshMainObjectives(int32_t seatId);

    //! \brief Marks every required main goal of this seat as reached (same selection as areMainObjectivesReached).
    //! Used by the level load test to satisfy the victory gate before it triggers the win.
    void markMainObjectivesReached(int32_t seatId);

    //! \brief Records a victory request until the seat's required goals allow it to be announced.
    void requestVictory(int32_t seatId);

    //! \brief True if an earlier script or generic victory is waiting for required goals.
    bool hasVictoryRequest(int32_t seatId) const;

    //! \brief Records the explicit presentation state for one seat and objective ID.
    void setObjectiveState(int32_t seatId, const std::string& id, LevelScriptObjectiveState state);

    //! \brief True when the loaded script contains a crossing condition; ordinary maps need no movement work.
    bool hasCrossingObservers() const { return mHasCrossingObservers; }
    //! \brief Observes one actual walked tile step; teleports and mere region presence are not input events.
    void observeCrossingStep(const std::string& creature, int32_t seatId, int32_t fromX, int32_t fromY,
        int32_t toX, int32_t toY);
    //! \brief Tests a completed ordered crossing recorded by one creature of this seat.
    bool wasRegionCrossed(int32_t seatId, const std::string& region, const std::string& direction,
        const std::string& afterTrigger) const;
    //! \brief Discards an unfinished candidate when a fresh creature gets the same internal name.
    void clearCreatureCrossings(const std::string& creature);

    //! \brief Records positive hostile creature damage at a target tile for matching region observers.
    void observeRegionAttack(int32_t attackingSeat, int32_t targetSeat, int32_t x, int32_t y);
    //! \brief True after this seat dealt actual creature damage to the target seat in the region.
    bool wasRegionAttacked(int32_t attackingSeat, int32_t targetSeat, const std::string& region) const;

    //! \brief True when the script requires attributed projectile deaths.
    bool hasShotObservers() const { return mHasShotObservers; }
    //! \brief Saves the lethal projectile source for a watched target; a different cause clears it.
    void observeFatalShot(const std::string& creature, int32_t attackingSeat);
    //! \brief Clears pending projectile credit after recovery or before a name is reused.
    void clearFatalShot(const std::string& creature);
    //! \brief Converts pending projectile credit into a recorded kill only at actual death.
    void completeShotKill(const std::string& creature);
    //! \brief True after an actual death attributed to a creature projectile of this seat.
    bool wasShotKilled(int32_t attackingSeat, const std::string& creature) const;

    //! \brief Observes an actual spawn instance without changing its name, party or behaviour.
    void observeSpawn(const std::string& trigger, int64_t actionIndex, const std::string& creatureName);
    //! \brief Records the latest living instance's death; templeSeat is -1 outside a temple.
    void observeSpawnDeath(const std::string& creatureName, int32_t templeSeat);
    //! \brief True when the source action spawned creatures and every observed instance was killed.
    //! \param templeSeat -1 permits any death location; otherwise each death must be on that seat's temple.
    bool areSpawnsCleared(const std::string& trigger, int64_t actionIndex, int32_t templeSeat) const;

    //! \brief Observes actual credited mining gold at a tile for explicitly watched regions only.
    void observeGoldMined(int32_t seatId, int32_t x, int32_t y, int64_t amount);
    //! \brief Returns credited gold mined by this seat from the named region's tiles.
    int64_t getGoldMinedInRegion(int32_t seatId, const std::string& regionName) const;
    //! \brief Saves the actual death tile watched by regional conditions or mission-item drops.
    void observeCreatureDeath(const std::string& creatureName, int32_t x, int32_t y);
    //! \brief Returns a watched creature's actual saved death tile, never its last living position.
    bool getCreatureDeathTile(const std::string& creatureName, int32_t& x, int32_t& y) const;
    //! \brief True only when a recorded actual death lies inside the named region.
    bool wasCreatureKilledInRegion(const std::string& creatureName, const std::string& regionName) const;

    //! \brief True when neither script definitions nor persistent runtime state exist.
    inline bool isEmpty() const
    { return mTriggers.empty() && mFlags.empty() && mTimers.empty() && mEvents.empty() && mObjectiveStates.empty() && mVictoryRequests.empty() && mCrossingProgress.empty() && mFatalShots.empty() && mSpawnObservations.empty() && mMinedGold.empty() && mCreatureDeathTiles.empty() && !mFreePossession && mPortalOff.empty() && mBlocked.empty() && mRegions.empty() && mBossRooms.empty() && mGuards.empty() && (mTimeLimitSeconds == TIME_LIMIT_NOT_SET) && (mCountdownSeconds == COUNTDOWN_NOT_SET) && (mWaveCountdownSeconds == COUNTDOWN_NOT_SET) && mOrders.empty() && mSlaps.empty() && (mSlapLimit < 0) && mStoneCarriers.empty() && mBagsFound.empty() && mChestsCracked.empty() && mTutorialStates.empty(); }

    //! \brief The triggers of the script. The caller may change them.
    inline std::vector<LevelScriptTrigger>& getTriggers()
    {
        mWatchedValid = false;
        return mTriggers;
    }

    //! \brief The triggers of the script.
    inline const std::vector<LevelScriptTrigger>& getTriggers() const
    { return mTriggers; }

    //! \brief The value of the flag, 0 if it was never set.
    int64_t getFlag(const std::string& name) const;
    //! \brief Sets the flag to the value.
    void setFlag(const std::string& name, int64_t value);

    //! Timers: a timer that was never started does not exist and counts 0 turns
    int64_t getTimerTurns(const std::string& name) const;
    //! \brief Starts the timer with the given name (or restarts it) and sets it to the given number of turns.
    void startTimer(const std::string& name, int64_t turns);

    //! Adds one turn to every running timer
    void advanceTimers();

    //! \brief All timers that were started.
    inline const std::map<std::string, LevelScriptTimer>& getTimers() const
    { return mTimers; }

    //! \brief True if the level starts with a possession (Action possess): it does not drain mana for it
    inline bool isFreePossession() const
    { return mFreePossession; }

    //! \brief Sets whether the possession of the level is free of mana costs
    //! \param free true to let the possession cost no mana
    inline void setFreePossession(bool free)
    { mFreePossession = free; }

    //! Portals of a seat that are switched off
    //! \brief Switches the portals of a seat off or on again (the portal action)
    //! \param seatId The seat whose portals change
    //! \param off true to stop the portals from attracting creatures
    void setPortalOff(int32_t seatId, bool off);
    //! \brief True if the portals of the seat are switched off by the script
    bool isPortalOff(int32_t seatId) const;

    //! Creature classes that cannot come to the dungeon of a seat
    //! \brief Keeps a creature class away from the dungeon of a seat or lets it come again (the available action)
    //! \param seatId The seat whose portals attract the class
    //! \param className The creature class
    //! \param blocked true to keep the class away
    void setCreatureBlocked(int32_t seatId, const std::string& className, bool blocked);
    //! \brief True if the script keeps the creature class away from the dungeon of the seat
    bool isCreatureBlocked(int32_t seatId, const std::string& className) const;

    //! Counts an event of a creature (and of the party it belongs to). Only the creatures and parties
    //! that a condition of the script names are counted.
    void recordEvent(const std::string& creatureName, const std::string& eventName);
    //! \brief Gets how often the event was counted for a creature name or a party tag, 0 if never.
    int64_t getEventCount(const std::string& tag, const std::string& eventName) const;

    //! \brief Counts an event of the player or of the creatures of a seat under the tag Seat<seatId> (only when a
    //! condition of the script watches that tag).
    void recordSeatEvent(int32_t seatId, const std::string& eventName);

    //! \brief The tag of the events of a seat: "Seat<seatId>".
    static std::string seatTag(int32_t seatId);

    //! \brief True if a client may report the event of its player: camera:moved, camera:zoomed, camera:turned,
    //! menu:<name> (lower case letters) or continue:<step or hint id> (letters, digits, '.', '_' and '-').
    static bool isPlayerInputEvent(const std::string& eventName);

    //! \brief Records that the seat took the item bag of the level file with that name (once per bag).
    void observeBagFound(int32_t seatId, const std::string& bagName);
    //! \brief True if the seat took the item bag of the level file with that name, or with "any" any of them.
    bool isBagFound(int32_t seatId, const std::string& bagName) const;

    //! \brief Records that a Workshop of the seat opened the chest of the level file with that name (once per chest).
    void observeChestCracked(int32_t seatId, const std::string& chestName);
    //! \brief True if a Workshop of the seat opened the chest of the level file with that name, or with "any" any of
    //! them.
    bool isChestCracked(int32_t seatId, const std::string& chestName) const;
    //! \brief True if the seat opened at least one chest of the level file and every chest of the level file that was
    //! opened (by any seat) was opened by it, while remainingChests chests of the level file are not opened yet
    //! (condition "chest cracked <seatId> all": true only when none remains).
    bool areAllChestsCracked(int32_t seatId, uint32_t remainingChests) const;

    //! \brief The tutorial window of the seat (a closed window if the script never opened one).
    LevelScriptTutorialState getTutorialState(int32_t seatId) const;
    //! \brief Changes the tutorial window of the seat; a change is marked to be sent to the player.
    void setTutorialState(int32_t seatId, const LevelScriptTutorialState& state);
    //! \brief The seats whose tutorial window changed since it was sent (after a load: every seat with a window).
    std::vector<int32_t> getUnsentTutorialSeats() const;
    //! \brief Marks the tutorial window of the seat as sent to its player.
    void markTutorialSent(int32_t seatId);

    //! Puts a creature into a party
    void addPartyMember(const std::string& party, const std::string& creatureName);

    //! \brief All counted events, by (creature name or party tag, event name), with their counts.
    inline const std::map<std::pair<std::string, std::string>, int64_t>& getEvents() const
    { return mEvents; }

    //! \brief All party memberships, by creature name, with the name of the party of the creature.
    inline const std::map<std::string, std::string>& getPartyMembers() const
    { return mPartyMembers; }

    //! Standing orders of the creatures (by creature name)
    void setOrder(const std::string& creatureName, const LevelScriptOrder& order);
    //! \brief Removes the standing order of the creature, if it has one.
    void clearOrder(const std::string& creatureName);
    //! Returns nullptr if the creature has no order
    const LevelScriptOrder* getOrder(const std::string& creatureName) const;
    //! Moves a goto order to the next waypoint, the order is a wait order after the last one
    void advanceOrder(const std::string& creatureName);

    //! Names of the creatures of a party (tag) that were created by a spawn action
    std::vector<std::string> getPartyMemberNames(const std::string& party) const;

    //! Counts a slap the player of the seat tries. Returns false if the slap limit refuses it.
    bool registerSlap(int32_t seatId);
    //! \brief Gets how many slaps the player of the seat tried so far, 0 if none.
    int64_t getSlaps(int32_t seatId) const;
    //! \brief Gets the number of slaps each player may do, a negative value means there is no limit.
    inline int64_t getSlapLimit() const
    { return mSlapLimit; }

    //! \brief Sets the number of slaps each player may do, a negative value removes the limit.
    inline void setSlapLimit(int64_t limit)
    { mSlapLimit = limit; }

    //! \brief All flags that were set.
    inline const std::map<std::string, int64_t>& getFlags() const
    { return mFlags; }

    //! \brief All named regions of the level.
    inline const std::vector<LevelScriptRegion>& getRegions() const
    { return mRegions; }

    //! \brief Returns the region with that name, nullptr if there is none
    const LevelScriptRegion* getRegion(const std::string& name) const;

    //! \brief Adds the region or, if the name is already used, moves that region
    void setRegion(const LevelScriptRegion& region);

    //! \brief Returns false if there was no region with that name
    bool removeRegion(const std::string& name);

    //! \brief The name of the first region that holds the tile, empty if there is none
    std::string getRegionNameAt(int32_t x, int32_t y) const;

    //! \brief A name of the form Region<number> that no region uses yet
    std::string getFreeRegionName() const;

    //! \brief Replaces all the regions, used by the editor when the server sends them
    void setRegions(const std::vector<LevelScriptRegion>& regions);

    //! \brief Marks the boss room of the seat (the BossRoom line): the hook of a level whose boss stands in place of
    //! the heart. A stone sent home goes to its central tile. A second call for the seat moves it.
    //! \param seatId The seat the boss room belongs to.
    //! \param area The rectangle of the room (the name is not used).
    //! \param shared True for the variant shared (the heart stands visible beside the bosses and shares one pool of
    //! health with them), false for variant A (hidden).
    void setBossRoom(int32_t seatId, const LevelScriptRegion& area, bool shared = false);

    //! \brief The boss room of the seat, nullptr if the level marks none.
    const LevelScriptRegion* getBossRoom(int32_t seatId) const;

    //! \brief True if the boss room of the seat is of the variant shared (BossRoom line ending in shared), false for
    //! variant A or a seat without a boss room.
    bool isBossRoomShared(int32_t seatId) const;

    //! \brief Records the creature as a guard of the seat (a guard order); a second call keeps the first seat.
    void registerGuard(const std::string& creatureName, int32_t seatId);

    //! \brief Every creature a guard order made a guard, by name, with the seat it guards for.
    inline const std::map<std::string, int32_t>& getGuards() const
    { return mGuards; }

    //! \brief All boss rooms, by seat.
    inline const std::map<int32_t, LevelScriptRegion>& getBossRooms() const
    { return mBossRooms; }

    //! \brief The tile a stone sent home is delivered to: the central tile of the seat's boss room when the level marks
    //! one, otherwise the central tile of its dungeon heart; with a boss room of the variant shared the heart stands
    //! visible beside the boss, so the heart comes first there.
    //! \param seatId The seat of the worker that brings the stone.
    //! \param hasHeart True if the seat has a dungeon heart.
    //! \param heartX The central tile of the heart (used only when hasHeart is true).
    //! \param heartY The central tile of the heart (used only when hasHeart is true).
    //! \param x Receives the tile.
    //! \param y Receives the tile.
    //! \return False if the seat has neither a boss room nor a heart.
    bool getStoneHomeTile(int32_t seatId, bool hasHeart, int32_t heartX, int32_t heartY, int32_t& x, int32_t& y) const;

    //! \brief All slap counts, by seat id.
    inline const std::map<int32_t, int64_t>& getSlapCounts() const
    { return mSlaps; }

    //! True if the tile is in a region that a boulder condition names: a golf ball stops there
    bool isBoulderHole(int32_t x, int32_t y) const;

    //! Creatures that carry a portal stone (it drops where they die)
    void addStoneCarrier(const std::string& creatureName);

    //! \brief Removes a creature from the stone carriers and forgets its last known tile.
    //! \param creatureName Name of the creature; nothing happens if it is not a carrier.
    void removeStoneCarrier(const std::string& creatureName);

    //! \brief The names of all creatures that carry a portal stone.
    inline const std::set<std::string>& getStoneCarriers() const
    { return mStoneCarriers; }

    //! The last tile a stone carrier was seen on (not saved)
    void setStoneCarrierTile(const std::string& creatureName, int32_t x, int32_t y);

    //! \brief Reads the last tile a stone carrier was seen on.
    //! \param creatureName Name of the stone carrier.
    //! \param x Receives the tile x coordinate when a tile is known.
    //! \param y Receives the tile y coordinate when a tile is known.
    //! \return True if a tile is known for that creature, false otherwise.
    bool getStoneCarrierTile(const std::string& creatureName, int32_t& x, int32_t& y) const;

    static const int64_t TIME_LIMIT_NOT_SET = -1;
    static const int64_t TIME_LIMIT_REMOVED = -2;

    //! \brief The time limit set by a script action, as the level second at which it runs out.
    //! TIME_LIMIT_NOT_SET if no action set one (the game duration setting applies),
    //! TIME_LIMIT_REMOVED if an action removed the limit.
    inline int64_t getTimeLimitSeconds() const
    { return mTimeLimitSeconds; }

    //! \brief Sets the time limit
    //! \param seconds The level second at which it runs out, TIME_LIMIT_NOT_SET or TIME_LIMIT_REMOVED
    inline void setTimeLimitSeconds(int64_t seconds)
    { mTimeLimitSeconds = seconds; }

    static const int64_t COUNTDOWN_NOT_SET = -1;

    //! \brief The HUD countdown set by a script action, as the level second at which it ends.
    //! COUNTDOWN_NOT_SET if there is none. Unlike a time limit, running out has no effect.
    inline int64_t getCountdownSeconds() const
    { return mCountdownSeconds; }

    //! \brief Sets the HUD countdown
    //! \param seconds The level second at which it ends, or COUNTDOWN_NOT_SET
    inline void setCountdownSeconds(int64_t seconds)
    { mCountdownSeconds = seconds; }

    //! \brief The HUD wave countdown set by a script action, as the level second at which it ends.
    //! COUNTDOWN_NOT_SET if there is none. Running out has no effect.
    inline int64_t getWaveCountdownSeconds() const
    { return mWaveCountdownSeconds; }

    //! \brief Sets the HUD wave countdown
    //! \param seconds The level second at which it ends, or COUNTDOWN_NOT_SET
    inline void setWaveCountdownSeconds(int64_t seconds)
    { mWaveCountdownSeconds = seconds; }

    //! \brief Moves a time limit and a countdown that are set so that it counts from a new level start, which is
    //! elapsedSeconds later than the current one. Used when a game is saved: the turn counter
    //! starts at 0 again when it is loaded.
    void rebaseTimeLimit(int64_t elapsedSeconds);

private:
    //! \brief Reads a saved Tutorial line (tokens t of the line). Returns false if it is malformed.
    bool importTutorialLine(const std::string& line, const std::vector<std::string>& t);
    //! \brief Reads a saved TutorialArea line (tokens t) into the window of its seat read before. Returns false if it
    //! is malformed or no Tutorial line of the seat came before it.
    bool importTutorialAreaLine(const std::vector<std::string>& t);

    bool mHasCrossingObservers;
    bool mHasShotObservers;
    std::map<std::string, int32_t> mFatalShots;
    std::vector<LevelScriptCrossingProgress> mCrossingProgress;
    std::map<std::pair<int32_t, std::string>, LevelScriptObjectiveState> mObjectiveStates;
    //! Seats with an original victory request deferred until all required goals are reached.
    std::set<int32_t> mVictoryRequests;
    std::vector<LevelScriptSpawnObservation> mSpawnObservations;
    std::map<int32_t, std::map<std::pair<int32_t, int32_t>, int64_t> > mMinedGold;
    std::map<std::string, std::pair<int32_t, int32_t> > mCreatureDeathTiles;
    std::vector<LevelScriptTrigger> mTriggers;
    std::map<std::string, int64_t> mFlags;
    std::map<std::string, LevelScriptTimer> mTimers;
    bool mFreePossession;
    std::set<int32_t> mPortalOff;
    std::set<std::pair<int32_t, std::string> > mBlocked;
    std::map<std::pair<std::string, std::string>, int64_t> mEvents;
    //! creature name -> party tag
    std::map<std::string, std::string> mPartyMembers;
    //! The creature names and party tags that the event conditions of the triggers name
    mutable std::set<std::string> mWatched;
    mutable bool mWatchedValid;
    std::vector<LevelScriptRegion> mRegions;
    //! The boss room of each seat that has one (BossRoom lines)
    std::map<int32_t, LevelScriptRegion> mBossRooms;
    //! The seats whose boss room is of the variant shared
    std::set<int32_t> mSharedBossRooms;
    //! The guards of the level (Guard lines), by creature name, with the seat each guards for
    std::map<std::string, int32_t> mGuards;
    int64_t mTimeLimitSeconds;
    int64_t mCountdownSeconds;
    int64_t mWaveCountdownSeconds;
    std::map<std::string, LevelScriptOrder> mOrders;
    std::map<int32_t, int64_t> mSlaps;
    int64_t mSlapLimit;
    std::set<std::string> mStoneCarriers;
    std::map<std::string, std::pair<int32_t, int32_t> > mStoneCarrierTiles;
    //! The names of the item bags of the level file each seat took
    std::map<int32_t, std::set<std::string> > mBagsFound;
    //! The names of the chests of the level file the Workshops of each seat opened
    std::map<int32_t, std::set<std::string> > mChestsCracked;
    //! The tutorial window of each seat that the script opened once
    std::map<int32_t, LevelScriptTutorialState> mTutorialStates;
    //! The seats whose tutorial window was sent to their player (not saved: a loaded game sends every window again)
    std::set<int32_t> mTutorialSent;
};

#endif // LEVELSCRIPT_H
