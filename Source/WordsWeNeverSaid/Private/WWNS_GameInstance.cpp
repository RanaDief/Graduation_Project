#include "WWNS_GameInstance.h"

#include "WWNSLog.h"

void UWWNS_GameInstance::Init()
{
    Super::Init();
    UE_LOG(LogWWNSProgression, Log, TEXT("Game instance %s started."), *GetClass()->GetName());
}
