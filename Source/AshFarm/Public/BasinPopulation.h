#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BasinEcology.h"
#include "BasinPopulation.generated.h"

class ABasinAnimal;
class UStaticMesh;

namespace Basin
{
    struct FRangeMember
    {
        int32 Tag;
        int32 Guide;
        bool Young;
        TArray<FVector> Route;
        float Start;
        float Size;
    };

    struct FRangePlan
    {
        FName Species;
        FString Name;
        FVector Centre=FVector::ZeroVector;
        TArray<FRangeMember> Members;
        TArray<TWeakObjectPtr<ABasinAnimal>> Residents;
        bool bCombatDefeated=false;
        double EligibleAt=0.;
        double SettledAt=0.;
    };

    struct FTrack
    {
        FBehaviour Life;
        TArray<FName> Journal;
        float Progress=0.f;
    };
}

/** One per Main world. Empty habitats hold route data and field notes only. */
UCLASS(NotBlueprintable, Transient)
class ASHFARM_API ABasinPopulation : public AActor
{
    GENERATED_BODY()

public:
    ABasinPopulation();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

#if WITH_EDITOR
    // Artists can inspect a set of families in PIE. An empty selection resumes the scheduler.
    UFUNCTION(BlueprintCallable, Category="Basin|Preview")
    bool PreviewFamilies(const TArray<int32>& LeaderTags);
#endif
    bool DefeatClan(int32 ClanId);
    bool EnsureCombatProbeMaw();

private:
    friend class ABasinAnimal;
    friend class FBasinBlastTest;
    void CityJoints(FName Kind,TMap<FName,FVector>& Pivots) const;
    UStaticMesh* CityPart(FName Kind,FName Joint,const TMap<FName,FVector>& Pivots);
    UPROPERTY(Transient)
    TMap<FName,TObjectPtr<UStaticMesh>> CityModels;
    void AddFarmRanges();
    void AddRange(int32 Id,FName Species,const FString& Name,FVector Centre,double Yaw);
    void Refresh(bool Initial);
    bool IsWatching() const;
    bool Settle(int32 Id);
    void Retire(ABasinAnimal& Animal);
    void ResolveBlast(int32 Id);
    void Dismiss(int32 Id,double Cooldown);
    void LinkResidents();
    bool bDefeatingClan=false;
    bool bHadThreat=false;
    TMap<int32,Basin::FRangePlan> Sites;
    TMap<int32,Basin::FTrack> Tracks;
    TSharedPtr<struct FStreamableHandle> RigCache;
#if WITH_EDITOR
    bool bPreview=false;
#endif
};
