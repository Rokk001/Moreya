/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef CREATURESTEPS_H
#define CREATURESTEPS_H

#include <string>

class GameMap;

//! \brief The kinds of steps a creature class makes (the families below sounds/Spatial/Footsteps).
enum class StepKind
{
    //! no steps of its own (a creature that floats)
    none,
    smallStep,
    medium,
    heavy,
    armoured,
    bones,
    crystal,
    huge,
    wings
};

//! \brief What a creature class sounds like when it moves: its steps, a loop that runs while it moves (a buzz, a float)
//! and a sound now and then between the steps (the wings of a large creature).
struct StepSound
{
    StepSound() :
        mKind(StepKind::medium)
    {}

    StepKind mKind;
    //! A family below sounds/Spatial that loops while the creature moves; empty = none
    std::string mLoopFamily;
    //! A family below sounds/Spatial played every few steps; empty = none
    std::string mExtraFamily;
};

//! \brief The footsteps of the creatures, client side only: every creature close to the listener that walks plays the
//! step of its class at every stride (on water, on a wooden bridge and on a claimed floor the ground decides the step),
//! a creature that walks into water splashes, one that walks into lava sizzles, and the creatures that float or buzz
//! have a loop while they move. Nothing is sent over the network.
namespace CreatureSteps
{
    //! \brief The step sound of a creature class (the class name of the creature definition).
    StepSound stepSoundOfClass(const std::string& className);

    //! \brief The family of the steps of a kind below sounds/Spatial, empty for StepKind::none.
    std::string familyOfKind(StepKind kind);

    //! \brief The distance in tiles a creature of the kind walks between two steps.
    double strideOfKind(StepKind kind);

    //! \brief Looks at the creatures near the listener once per frame and plays their steps, splashes and loops.
    //! \param gameMap The map of the client (nullptr stops every loop).
    //! \param timeSinceLastFrame Seconds since the last frame.
    void update(GameMap* gameMap, double timeSinceLastFrame);

    //! \brief Stops every loop and forgets every creature (a new map, the end of the game).
    void clear();
}

#endif // CREATURESTEPS_H
