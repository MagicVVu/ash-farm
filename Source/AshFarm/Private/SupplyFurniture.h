#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;

struct FStorageFront
{
    FVector2D Size=FVector2D::ZeroVector;
    bool Door=false;
    TWeakObjectPtr<UStaticMeshComponent> Existing;

    bool IsSet() const { return Size.X>0; }
};

// Only nearby furniture has moving parts. The fixed carcass keeps its existing
// pawn collision. The faces below are ray targets in the supply interaction.
struct FStorageMotion
{
    FStorageFront Front;
    FTransform Closed;
    FTransform Original;
    TWeakObjectPtr<UStaticMeshComponent> Panel, Other, Shelf;
    float Progress=0;
    bool Open=false;

    void Build(AActor* Stand,const FStorageFront& InFront);
    void Position(AActor* Item);
    void Restore();
    FTransform Face(bool Second=false) const;
    FTransform Tray() const;
    bool Moving() const { return Progress!=(Open?1.f:0.f); }
    double Width() const { return Front.Size.X/(Other.IsValid()?2.:1.); }
};
