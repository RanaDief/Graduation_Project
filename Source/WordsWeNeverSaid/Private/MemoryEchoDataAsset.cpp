#include "MemoryEchoDataAsset.h"

#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

TArray<FSoftObjectPath> UMemoryEchoDataAsset::GetPresentationAssets() const
{
    TArray<FSoftObjectPath> Paths;
    if (!EchoAudio.IsNull())
    {
        Paths.Add(EchoAudio.ToSoftObjectPath());
    }
    if (!EchoVFX.IsNull())
    {
        Paths.Add(EchoVFX.ToSoftObjectPath());
    }
    return Paths;
}
