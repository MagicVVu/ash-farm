#include "TradeStation.h"
#include "AshFarmFoley.h"
#include "ItemFoley.h"
#include "AshFarmWarehouse.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "AshFarmInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "FarmSeason.h"
#include "Kismet/GameplayStatics.h"

ATradeStation::ATradeStation()
{
    PrimaryActorTick.bCanEverTick = false;
    auto* Radio = CreateDefaultSubobject<UBoxComponent>(TEXT("RadioInteraction"));
    SetRootComponent(Radio);
    Radio->InitBoxExtent(FVector(44, 65, 42));
    Radio->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Radio->SetCollisionResponseToAllChannels(ECR_Ignore);
    Radio->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Radio->SetCanEverAffectNavigation(false);
}

ATradeStation* ATradeStation::Find(UWorld* World)
{
    for (TActorIterator<ATradeStation> It(World); It; ++It)
        if (!It->IsActorBeingDestroyed()) return *It;
    return nullptr;
}

void ATradeStation::InstallAtWarehouse(UWorld* World)
{
    // A station explicitly placed by a designer takes priority.
    if (Find(World)) return;
    AAshFarmWarehouse* Depot = nullptr;
    USceneComponent* Parent = nullptr;
    FTransform Anchor = FTransform::Identity;
    for (TActorIterator<AAshFarmWarehouse> It(World); It; ++It)
    {
        if (auto* Radio = It->FindComponentByTag<USceneComponent>(TEXT("RadioDesk")))
        {
            Depot = *It;
            Parent = Radio;
            Anchor = Radio->GetComponentTransform();
            break;
        }
        // Some cooked levels omit the construction-script marker components.
        // Keep the first Blueprint anchor as a fallback until all desks are checked.
        if (Depot) continue;
        const FVector* Local = It->GetStationMarker(TEXT("RadioDesk"));
        if (!Local) continue;
        Depot = *It;
        Parent = Depot->GetRootComponent();
        Anchor = FTransform(*Local) * Depot->GetActorTransform();
    }
    if (!Depot || !Parent)
    {
        UE_LOG(LogTemp, Warning, TEXT("No RadioDesk marker. Starter seeds remain available at the depot."));
        return;
    }
    // RadioDesk marks where the operator stands. Hit the radio on the desk,
    // leaving the stock terminal and the aisle's collision profiles intact.
    const FVector Location = Anchor.TransformPosition(FVector(-93, 34, 6));
    FActorSpawnParameters Params;
    Params.Owner = Depot;
    auto* Station = World->SpawnActor<ATradeStation>(Location, Anchor.Rotator(), Params);
    if (Station) Station->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);
}

bool ATradeStation::RequestSeed(FName ResourceId)
{
    return RequestStarterSeed(GetWorld(), ResourceId);
}

bool ATradeStation::RequestStarterSeed(UWorld* World, FName ResourceId)
{
    if (!World || !World->GetGameInstance()) return false;
    if (ResourceId != "Seed_Carrot" && ResourceId != "Seed_Cabbage") return false;
    auto* Season = World->GetGameState<AFarmSeason>();
    if ((Season && !Season->Result.IsNone()) || UGameplayStatics::IsGamePaused(World)) return false;
    auto* Inventory = World->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    const bool Received=Inventory && Inventory->HasCategory(ResourceId, "Seed") && !Inventory->GetQuantity(ResourceId)
        && Inventory->AddResource(ResourceId, 1) == 1;
    if (Received)
    {
        UAshFarmFoley::Play(World,"SeedRadio",.41f);
        ItemFoley::Pick(World,ResourceId);
    }
    return Received;
}

void ATradeStation::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    auto* PC = Cast<AFarmPlayerController>(Controller);
    if (PC && PC->Terminal) PC->Terminal->Command("SeedRadio");
}
