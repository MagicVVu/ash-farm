#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CitySupplies.generated.h"

class AFarmPlayerController;
struct FCitySupplyScene;

// Stable AFD1 indices shared with ny_supplies.py. The first five slots are edible.
enum class ECitySupply : uint8 { Water, Crackers, Apple, Bread, Rice, Rifle, Ammo556, Laser, Medkit,
    CarrotSeed, CabbageSeed, Carrot, Cabbage, Potato, Corn, Beet,
    DesertEagle, Launcher, Ammo50AE, Rocket };

struct FCitySupplyInfo
{
    FName Id;
    const TCHAR* Label;
    int32 Restore;
    static constexpr int32 Rations=5;
    static constexpr int32 FoodSlots=Rations+5;
    static const FCitySupplyInfo& Food(int32 I);
    static const FCitySupplyInfo* FindFood(FName Id, ECitySupply* OutKind=nullptr);
    static const FCitySupplyInfo& Get(ECitySupply Kind);
};

UCLASS()
class ASHFARM_API UCitySupplies final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    virtual TStatId GetStatId() const override;
    virtual void Tick(float Seconds) override;

    // Upper floors supply their own furniture anchors, in world centimetres.
    void Place(AActor* Floor, const FTransform& Pose, ECitySupply Kind, int32 Quantity);
    // World-space centre of the closed front. -X faces the player, dimensions are width and height.
    void PlaceStorage(AActor* Owner, const FTransform& Pose, FVector2D Size, bool bDoor,
        ECitySupply Kind, int32 Count, UStaticMeshComponent* ExistingFront=nullptr);
    // Desktop uses the camera. Touch supplies the tracked pointing pose and draws a tip at Contact.
    bool Focus(AFarmPlayerController& Player, FString& Prompt, bool Take=false,
        const FTransform* Aim=nullptr, FVector* Contact=nullptr);

private:
    TSharedPtr<FCitySupplyScene> Scene;
};
