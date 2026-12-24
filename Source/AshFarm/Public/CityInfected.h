#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "CityInfected.generated.h"

class ACityInfectedDirector;
class AFarmPlayerController;
class UStaticMeshComponent;
class UCapsuleComponent;
struct FStreamableHandle;

// PIE can host several worlds at once. Keep the HUD lookup world-local and constant time.
UCLASS()
class ASHFARM_API UCityInfectedRegistry : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<ACityInfectedDirector> Director;
    TWeakObjectPtr<class ANightWatch> Watch;
};

UCLASS(Transient, NotBlueprintable)
class ASHFARM_API ACityInfected : public AActor
{
    GENERATED_BODY()
public:
    ACityInfected();
    UFUNCTION(BlueprintPure, Category="Infected") FName GetVariant() const;
    UFUNCTION(BlueprintPure, Category="Infected") FName GetAction() const;
    UFUNCTION(BlueprintPure, Category="Infected") float GetHealth() const { return Health; }
    UFUNCTION(BlueprintPure, Category="Infected") float GetMaxHealth() const;
    UFUNCTION(BlueprintPure, Category="Infected") bool IsDead() const { return Health<=0.f; }
    UFUNCTION(BlueprintPure, Category="Infected") int32 GetAttackCount() const { return AttackCount; }
    UFUNCTION(BlueprintPure, Category="Infected") FVector GetSpawnPoint() const { return Home; }
    UFUNCTION(BlueprintPure, Category="Infected") FName GetBreachPhase() const;
    UFUNCTION(BlueprintPure, Category="Infected") bool IsRaider() const { return bRaider; }
    bool ApplyCombatHit(float Damage, APawn* Shooter, const FHitResult* Contact=nullptr);
    bool ApplySupportHit(float Damage, FVector Origin, const FHitResult* Contact=nullptr);
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Infected|Preview")
    static TArray<ACityInfected*> PreviewHits(UWorld* World, FVector Center, float Yaw);
#endif

private:
    friend class ACityInfectedDirector;
    friend class FFarmBreachTest;
    friend class FFarmRocketBlastTest;
    friend class FMonsterBloodTest;
    friend class ANightWatch;
    enum class ERoute : uint8 { Street, Gate, Approach, Brace, Climb, Crest, Drop, Vault, Inside };
    enum class EStrike : uint8 { Player, Gate, Facility };
    ERoute Route=ERoute::Street;
    EStrike Victim=EStrike::Player;
    FVector Foot=FVector::ZeroVector, Inward=FVector::ZeroVector, Landing=FVector::ZeroVector;
    FVector Waypoint=FVector::ZeroVector;
    TWeakObjectPtr<AActor> Facility;
    float Progress=0, Lip=0, AirSpeed=0, Seek=0, Repath=0, Stall=0, Lost=0;
    bool bNorth=false, bHasTrail=false, bStreetVault=false;
    void FallFromWall(float Dt);
    bool TryVault(FVector Heading);
    bool bRaider=false;
    void UpdateVoice(bool bDetected);
    float RaidAge=0.f;
    float GateOffset=0.f;
    float MarchRate=1.f;
    int32 NextInCell=INDEX_NONE;
    enum class EMode : uint8 { Roam, Pursue, Windup, Recover, Dead };
    EMode Mode = EMode::Roam;
    int32 Kind = 0;
    float Health = 0.f;
    float Elapsed = 0.f;
    float Timer = 0.f;
    float Stride = 0.f;
    float Flinch = 0.f;
    float SpitAge = 0.f;
    float PoseDelay = 0.f;
    float PendingSeconds = 0.f;
    float UntilUpdate = 0.f;
    float Steering = 1.f;
    FVector WallTangent = FVector::ZeroVector;
    float WanderTime = 0.f;
    float Memory = 0.f;
    int32 Doorway = INDEX_NONE;
    float Speed = 0.f;
    int32 AttackCount = 0;
    FVector Home = FVector::ZeroVector;
    FVector Goal = FVector::ZeroVector;
    FVector LockedAim = FVector::ZeroVector;
    FVector GlobVelocity = FVector::ZeroVector;
    UPROPERTY(Transient) TObjectPtr<UCapsuleComponent> Hitbox;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Glob;
    bool Configure(int32 InKind, FRandomStream& Random);
    void Step(float Dt, AFarmPlayerController* PC, ACityInfectedDirector& Director, bool bEngage);
    bool MoveAlong(FVector Heading, float Distance, const FRotator& Facing);
    void Pose(TArray<FTransform>* Batch=nullptr);
    static UStaticMesh* RaidMesh(int32 Variant,int32 JointIndex);
    static constexpr int32 JointCount=10;
    void Strike(AFarmPlayerController* PC);
    void FlyGlob(float Dt, AFarmPlayerController* PC, bool bCanHurt);
    bool TrackTarget(const AFarmPlayerController* PC, double SightRange, FVector& Aim, bool& InReach) const;
    void Enter(EMode NewMode, float Seconds);
};

UCLASS(Transient, NotBlueprintable)
class ASHFARM_API ACityInfectedDirector : public AActor
{
    GENERATED_BODY()
public:
    ACityInfectedDirector();
    static ACityInfectedDirector* Find(const UWorld* World);
    static ACityInfectedDirector* Install(UWorld* World);
    virtual void Tick(float DeltaSeconds) override;
    UFUNCTION(BlueprintPure, Category="Infected") FString GetWarning() const;
    UFUNCTION(BlueprintPure, Category="Infected") int32 GetActiveCount() const;
    UFUNCTION(BlueprintPure, Category="Infected") int32 GetSpawnCount() const { return Spawned; }
    UFUNCTION(BlueprintPure, Category="Infected") int32 GetDefeatCount() const { return Defeated; }
    UFUNCTION(BlueprintPure, Category="Infected") int32 GetLimit() const { return Limit; }
    UFUNCTION(BlueprintPure, Category="Infected") float GetNextWaveDelay() const { return NextWave; }
private:
    friend class ACityInfected;
    friend class ANightWatch;
    static constexpr int32 Limit = 8;
    UPROPERTY(Transient) TArray<TObjectPtr<ACityInfected>> Residents;
    TSharedPtr<FStreamableHandle> Library;
    FRandomStream Random;
    TArray<int32> Variants;
    TWeakObjectPtr<ACityInfected> Danger;
    struct FExclusion { FVector Location; float Age; };
    TArray<FExclusion> Cooldowns;
    int32 Spawned = 0;
    int32 Defeated = 0;
    float NextWave = .75f;
    int32 PlayerDoor = INDEX_NONE;
    FVector LastDoorSample = FVector::ZeroVector;
    void Populate(AFarmPlayerController* PC);
    void OnDefeat(FVector Position);
    FVector Separation(const ACityInfected& Visitor) const;
};
