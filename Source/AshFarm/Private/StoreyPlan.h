#pragma once
#include "CoreMinimal.h"

namespace Storeys
{
struct FStop
{
    int32 Floor;
    FVector Base;
    float Depth,Width,Height;
};
struct FBuilding
{
    FString Label;
    FQuat Rotation;
    int32 Kind,Style,Seed;
    TArray<FStop> Stops;
    bool Stairs() const { return Kind==0; }
    FString Deck(int32 Index) const;
};

AActor* Assemble(UWorld* World, const FBuilding& Building, int32 Index);
}
