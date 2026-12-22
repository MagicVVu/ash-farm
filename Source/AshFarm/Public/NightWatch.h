#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FarmInteractable.h"
#include "NightWatch.generated.h"

class ACityInfected;
class AFarmGate;
class AFarmPlayerController;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class USoundBase;

UCLASS(Transient,NotBlueprintable)
class ASHFARM_API AWatchGun : public AActor, public IFarmInteractable
{
    GENERATED_BODY()
public:
    AWatchGun();
    void Assemble(bool Beam, bool Preview);
    void Track(float Dt, const TArray<TObjectPtr<ACityInfected>>& Horde);
    void SetIndicator(bool Ready);
    virtual void OnFarmInteracted_Implementation(APlayerController* Controller) override;
    UFUNCTION(BlueprintPure,Category="Watch") int32 GetShots() const { return Shots; }
    UFUNCTION(BlueprintPure,Category="Watch") bool IsLaser() const { return bLaser; }
    UFUNCTION(BlueprintPure,Category="Watch") bool IsPreview() const { return bGhost; }
    static int32 Cost(bool Beam) { return Beam ? 5 : 3; }
private:
    UPROPERTY() TObjectPtr<USceneComponent> Head;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Ray;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Stripe;
    UPROPERTY() TObjectPtr<USoundBase> Sound;
    UPROPERTY() TObjectPtr<class USpotLightComponent> Searchlight;
    bool bLaser=false, bGhost=false, bReady=false;
    float Delay=0, Glow=0, Search=0;
    int32 Shots=0;
    TWeakObjectPtr<ACityInfected> Target;
};

UCLASS(Transient,NotBlueprintable)
class ASHFARM_API ANightWatch : public AActor
{
    GENERATED_BODY()
public:
    ANightWatch();
    static void Install(UWorld* W,bool Estate);
    static ANightWatch* Find(const UWorld* W);
    virtual void Tick(float DeltaSeconds) override;
    FString Status() const;
    FString SiteError(FVector Location,bool Laser) const;
    UFUNCTION(BlueprintCallable,Category="Watch") bool Deploy(FVector Location,bool Laser);
    UFUNCTION(BlueprintCallable,Category="Watch") bool Pack(AWatchGun* Gun);
    UFUNCTION(BlueprintPure,Category="Watch") int32 GetGunCount() const { return Battery.Num(); }
    UFUNCTION(BlueprintPure,Category="Watch") int32 GetKills() const { return Kills; }
    UFUNCTION(BlueprintPure,Category="Watch") int32 GetRaiders() const;
    UFUNCTION(BlueprintPure,Category="Watch") int32 GetNightTotal() const { return Arrivals; }
    UFUNCTION(BlueprintPure,Category="Watch") int32 GetWavePeak() const { return Peak; }
    UFUNCTION(BlueprintPure,Category="Watch") int32 GetPendingCount() const { return Pending; }
    UFUNCTION(BlueprintPure,Category="Watch") int32 GetWave() const { return Wave; }
    UFUNCTION(BlueprintPure,Category="Watch") float GetGateHealth() const;
    UFUNCTION(BlueprintPure,Category="Watch") AFarmGate* GetFarmGate(bool bNorth) const;
    UFUNCTION(BlueprintPure,Category="Watch") FVector GetGate() const { return Gate; }
    UFUNCTION(BlueprintCallable,Category="Watch") bool Restore();
private:
    friend class ACityInfected;
    friend class ACityInfectedDirector;
    friend class FFarmBreachTest;
    UPROPERTY() TObjectPtr<AFarmGate> South;
    UPROPERTY() TObjectPtr<AFarmGate> North;
    struct FWall { FVector Foot, Inward, Landing; float Lip; };
    TArray<FWall> Walls;
    void SurveyWalls();
    void Approach(ACityInfected& Enemy,int32 Panel);
    void FollowIntoFarm(ACityInfected& Enemy);
    bool Traverse(ACityInfected& Enemy,float Dt);
    void StepBreach(ACityInfected& Enemy,float Dt,AFarmPlayerController* PC);
    void Advance(ACityInfected& Enemy,FVector Aim,float Dt,bool bRoute);
    FVector Separation(const ACityInfected& Enemy) const;
    AActor* PickFacility(ACityInfected& Enemy);
    FVector Course(ACityInfected& Enemy,FVector Destination,float Dt);
    TArray<TWeakObjectPtr<AActor>> Facilities;
    struct FCourse { FVector Corner; double Expires; };
    TMap<FIntVector,FCourse> Paths;
    TMap<TWeakObjectPtr<AActor>,TArray<TWeakObjectPtr<ACityInfected>>> Positions;
    int32 PathBudget=0, AssaultPanels=0, SpawnMisses=0;
    double NextReport=0;
    FString Alert;
    void StepRaid(ACityInfected& Enemy,float Dt,AFarmPlayerController* PC);
    bool SpawnRaider();
    bool PrepareMeshes(int32 Kind);
    void UpdateMeshes(bool Show);
    void Disperse();
    void Notice(const FString& Text);
    UPROPERTY() TArray<TObjectPtr<ACityInfected>> Horde;
    UPROPERTY() TArray<TObjectPtr<AWatchGun>> Battery;
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Batches;
    UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Floods;
    TArray<TArray<FTransform>> Poses;
    TMap<FIntPoint,int32> CellHeads;
    FRandomStream RaidRandom;
    FVector Gate=FVector::ZeroVector;
    int32 Sign=-1;
    int32 Night=0,Wave=0,Pending=0,Kills=0,Arrivals=0,Peak=0,Slot=0;
    bool bRaid=false,bBusy=false;
    float Integrity=100.f,Interval=0.f,MarchTime=0.f;
};
