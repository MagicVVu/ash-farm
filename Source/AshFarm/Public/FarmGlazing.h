#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "FarmGlazing.generated.h"

struct FFarmWindowScene;
class AEclipseBasin;

/** One ledger per play world. A facade is resident only while its street is visible. */
UCLASS()
class ASHFARM_API UFarmWindowSystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    void AddPane(AActor* Owner, FVector Center, FVector Across, FVector Up, bool bSolid);
    void RegisterBasinSkylights(AEclipseBasin* Basin);

    /** First intact light along a segment, with opaque world geometry occluding the hit. */
    UFUNCTION(BlueprintCallable, Category="Farm|Glazing")
    bool Strike(FVector Start, FVector End, AActor* Ignore = nullptr, bool bPreview = false);

    /** Replace a weapon's existing visibility hit only if intact glass comes first.
     *  Preview resolves parallax and interaction occlusion without breaking a pane. */
    bool Intercept(FVector Start, FVector End, FHitResult& Hit, bool bPreview = false);

    UFUNCTION(BlueprintPure, Category="Farm|Glazing")
    int32 BrokenCount() const;

private:
    TSharedPtr<FFarmWindowScene> Scene;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UObject>> Resources;
};

namespace FarmGlazing
{
    // Full axes in world centimetres. Frames and sills belong to the building.
    inline void Add(AActor* Owner, FVector Center, FVector Across, FVector Up, bool bSolid)
    {
        if (Owner)
            if (auto* System = Owner->GetWorld()->GetSubsystem<UFarmWindowSystem>())
                System->AddPane(Owner,Center,Across,Up,bSolid);
    }
}
