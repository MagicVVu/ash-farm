#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

class APlantBed;
namespace Farmstead
{
    struct FEastBuilding
    {
        int North, Floors;
        int Base(int Floor) const { return 6+500*Floor+(North==-2460 && Floor>0?100:0); }
        bool Research() const { return North==-6160; }
        FVector Pad(int Floor) const
        {
            return Research()?FVector(North-360,3410,Base(Floor)):FVector(North-280,3070,Base(Floor));
        }
    };
    inline constexpr FEastBuilding East[]={{-450,5},{-2460,3},{-4540,4},{-6160,3}};

    enum class EStation : uint8 { None, KeepUp, KeepDown, EastLift, Clinic };
    struct FStation
    {
        EStation Kind = EStation::None;
        const FEastBuilding* Building = nullptr;
        int32 Floor = INDEX_NONE;
        bool operator==(const FStation& Other) const
        {
            return Kind == Other.Kind && Building == Other.Building && Floor == Other.Floor;
        }
    };
    enum class EClinicReply : uint8 { Invalid, Welcome, Healthy, Treated, Busy, Talk, Radio, Quiet };
    FStation FindStation(APawn* Pawn);
    // Both buildings and the keep use zero-based floors. Check the original stop again on activation.
    bool Travel(APawn* Pawn, const FStation& Expected, int32 Destination);
    EClinicReply ClinicAction(APawn* Pawn, FName Action);
    bool UseLift(APawn* Pawn);
    bool Install(UWorld* World);
    void LabWindows(AActor* Owner);
    void Refresh(APlantBed* Bed,UStaticMesh* Mesh);
    constexpr double HalfLength=850, HalfWidth=670;
    inline FVector WorkingExtent(const AActor* Bed)
    {
        return Bed && Bed->ActorHasTag("ProductionField")?FVector(HalfLength,HalfWidth,0):FVector(220,394,0);
    }
}
