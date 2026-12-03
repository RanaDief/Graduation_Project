#pragma once

#include "Engine/EngineTypes.h"

/**
 * Trace channel used by the interaction component to find objects the player
 * can use. Declared as "Interactable" in Config/DefaultEngine.ini. Everything
 * ignores it by default; interactable objects opt in by blocking it (the
 * inspectable and carryable components do this for their owner).
 */
constexpr ECollisionChannel ECC_WWNSInteractable = ECC_GameTraceChannel1;
