#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AIController.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "NPCWork.generated.h"

class APlantBed;
class AFieldWorker;
class UFarmDispatch;

UINTERFACE()
class ASHFARM_API UNPCWorkable : public UInterface
{
    GENERATED_BODY()
};

class ASHFARM_API INPCWorkable
{
    GENERATED_BODY()
public:
    virtual bool AcceptsWork(FName Kind) const=0;
};

USTRUCT()
struct FWorkOrder
{
    GENERATED_BODY()
    int32 Id=0;
    FName Kind;
    TWeakObjectPtr<APlantBed> Bed;
    TWeakObjectPtr<class UPlantBase> Crop;
    int32 Waterings=0;
    FVector Site=FVector::ZeroVector;
    TWeakObjectPtr<AFieldWorker> Assigned;
    bool bSettling=false;
};

UCLASS()
class ASHFARM_API AFieldAI : public AAIController
{
    GENERATED_BODY()
public:
    bool Approach(FVector Point);
};

UCLASS()
class ASHFARM_API UFieldWork : public UActorComponent
{
    GENERATED_BODY()
public:
    int32 Job=0;
    float Elapsed=0;
    float Duration=0;
    FVector Goal=FVector::ZeroVector;
    FVector Home=FVector::ZeroVector;
    FName Phase="Idle";
    bool Move(FVector Center,FVector Extent,FName Next);
    void Step(float Delta);
    void Release();
};

UCLASS()
class ASHFARM_API AFieldWorker : public ACharacter
{
    GENERATED_BODY()
public:
    AFieldWorker();
    virtual void CalcCamera(float DeltaTime,FMinimalViewInfo& View) override;
    void Prepare(int32 Index);
    virtual void Tick(float Delta) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UPROPERTY()
    TObjectPtr<UFieldWork> Work;
    UPROPERTY()
    TObjectPtr<class UPoseableMeshComponent> Body;
    int32 Number=0;
private:
    void Animate(float Delta);
    float Cycle=0;
    float Lean=0;
    float Walking=0;
    bool bAtRestPose=false;
    TMap<FName,FTransform> Rest;
};

UCLASS()
class ASHFARM_API UFarmDispatch : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void OnWorldEndPlay(UWorld& World) override;
    UFUNCTION(BlueprintCallable,Category="Workers")
    int32 Submit(FName Kind,APlantBed* Bed,FVector Site);
    UFUNCTION(BlueprintCallable,Category="Workers")
    bool Cancel(int32 Id);
    UFUNCTION(BlueprintPure,Category="Workers")
    int32 Count() const { return Queue.Num(); }
    void Schedule();
    void Finish(int32 Id,const FString& Result,bool bSuccess=false);
    void StartCrew();
    void Signal();
    TArray<FWorkOrder> Queue;
    TArray<TWeakObjectPtr<AFieldWorker>> Crew;
    FSimpleMulticastDelegate Changed;
    FString Last;
    FWorkOrder* Find(int32 Id);
    static FString Title(FName Kind);
    bool bClosing=false;
private:
    FTimerHandle DispatchTimer;
    bool bStartedNav=false;
    bool bRetriedNav=false;
    int32 NextId=1;
};
