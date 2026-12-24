#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BasinEcology.h"
#include "BasinAnimal.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class ABasinPopulation;
struct FCollisionQueryParams;

/** Wild inhabitants of Main. Habitat, food and sightings last for this world only. */
UCLASS()
class ASHFARM_API ABasinAnimal : public AActor
{
    GENERATED_BODY()

public:
    ABasinAnimal();
    static void Populate(UWorld* World);
    static void GatherRigPaths(TArray<FSoftObjectPath>& Assets);
    static TArray<ABasinAnimal*> Census(UWorld* World);
    static constexpr int32 PopulationLimit() { return 24; }
    static FString Distribution(UWorld* World,FName Tab);
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    FString GetHabitatName() const { return HabitatName; }
    virtual void Tick(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    virtual void BecomeViewTarget(APlayerController* PC) override;
    virtual void EndViewTarget(APlayerController* PC) override;
    void ReverseView() { bOtherBank = !bOtherBank; }

    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    FName GetSpecies() const { return Life.Species; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    FName GetBehaviour() const { return Life.Action; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    int32 GetCacheCount() const { return Life.Cached; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    int32 GetWildFood() const { return Life.Forage; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    int32 GetRecordCount() const { return Journal.Num(); }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    bool AtRefuge() const { return !Life.Flying() && Distance < .1f; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    bool IsMonster() const { return Life.Monster(); }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    bool IsAirborne() const { return Life.Flying(); }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    int32 GetTagNumber() const { return Number; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    int32 GetClanId() const { return ClanId; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    int32 GetGuideId() const { return Guide.IsValid() ? Guide->Number : 0; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    bool IsLeader() const { return Number>0 && Leader.Get()==this; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    bool IsYoung() const { return bYoung; }
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    int32 GetFamilyCache() const;
    UFUNCTION(BlueprintPure, Category="Basin|Wildlife")
    bool IsClanView() const { return bClanView; }
    UFUNCTION(BlueprintPure,Category="Combat") bool IsDefeated() const { return bCombatDefeated; }
    UFUNCTION(BlueprintPure,Category="Combat") float GetCombatHealth() const { return CombatHealth; }
    bool ApplyCombatHit(float Damage,AActor* Source,const FHitResult* Contact=nullptr);
    static bool BlastWildlife(UWorld* World,const FVector& Origin,float Radius,AActor* Source,
        const FCollisionQueryParams* CoverQuery=nullptr);

    void SetClanView(bool bShow);
    FString ClanTitle() const;
    FString NamePlate() const;
    FString StatusText() const;
    FString Account() const;
    FString WarningText(const FVector& Visitor) const;
    bool Record();
    FString Notes() const;

private:
    friend class ABasinPopulation;
    friend class FBasinBlastTest;
    FString HabitatName;
    bool Settle(ABasinPopulation& Population, FName Kind, int32 Id, const TArray<FVector>& Trail, float Start, float Size);
    bool CreateRig(ABasinPopulation& Population);
    void ShapeYoung();
    void FrameClan(float DeltaTime, FVector& Focus, FVector& Offset, float& Scale);
    void SenseClan(Basin::FSenses& Seen, const class APawn* Visitor);
    FString SpeciesTitle() const;
    UStaticMeshComponent* Mesh(const FString& Asset, USceneComponent* Parent, FVector Offset, class UStaticMesh* Built=nullptr);
    void MoveAlong(float DeltaSeconds, float Speed);
    void Fly(float Dt, const Basin::FSenses& Seen);
    void PoseFlight();
    void PoseFrontier(float Dt);
    void Pose(float DeltaSeconds);
    void HabitatProp(const FString& Asset, FVector Position, float Scale);
    FVector Point(float Along) const;
    Basin::FBehaviour Life;
    int32 Number = 0;
    int32 ClanId = 0;
    bool bYoung = false;
    UPROPERTY(Transient) bool bCombatDefeated=false;
    UPROPERTY(Transient) float CombatHealth=500.f;
    UPROPERTY(Transient) float NextAttackAt=0.f;
    bool bClanView = false;
    bool bGroupThreat = false;
    bool bGroupShadow = false;
    bool bCityThreat = false;
    float PhaseOffset = 0.f;
    float ViewDistance = 0.f;
    float InitialSize = 1.f;
    TWeakObjectPtr<ABasinAnimal> Guide;
    TWeakObjectPtr<ABasinAnimal> Leader;
    TArray<TWeakObjectPtr<ABasinAnimal>> Family;
    float Distance = 0.f;
    float Length = 0.f;
    float SizeFactor = 1.f;
    float Time = 0.f;
    float PoseAge = 0.f;
    float Cycle = 0.f;
    float Gait = 0.f;
    float Feeding = 0.f;
    float Crouch = 0.f;
    float Facing = 0.f;
    float PitchOnSlope = 0.f;
    float Heading = 0.f;
    float LensYaw = 0.f;
    FVector Centre = FVector::ZeroVector;
    FVector Radii = FVector::ZeroVector;
    float OrbitPhase = 0.f;
    float FlightLift = 0.f;
    float WingPhase = 0.f;
    float Display = 0.f;
    bool bOtherBank = false;
    UPROPERTY(Transient)
    TObjectPtr<class UPointLightComponent> Fill;
    UPROPERTY(Transient)
    TObjectPtr<class USoundWave> Call;
    UPROPERTY(Transient)
    TObjectPtr<class USoundWave> Roar;
    TArray<FVector> Path;
    TArray<float> Marks;
    TArray<FName> Journal;
    TArray<TWeakObjectPtr<ABasinAnimal>> Neighbours;
    TMap<FName,FVector> Joints;
    UPROPERTY(Transient)
    TMap<FName,TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> WildGrass;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Sprout;
    UPROPERTY(Transient)
    TObjectPtr<UBoxComponent> CombatHitbox;
    UPROPERTY(Transient)
    bool bCombatReady=false;
};
