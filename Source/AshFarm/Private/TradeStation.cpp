#include "TradeStation.h"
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
    for (TActorIterator<AAshFarmWarehouse> It(World); It; ++It)
    {
        USceneComponent* Radio = It->FindComponentByTag<USceneComponent>(TEXT("RadioDesk"));
        if (!Radio) continue;
        const FTransform Anchor = Radio->GetComponentTransform();
        // RadioDesk marks where the operator stands. Hit the radio on the desk,
        // leaving the stock terminal and the aisle's collision profiles intact.
        const FVector Location = Anchor.TransformPosition(FVector(-93, 34, 6));
        FActorSpawnParameters Params;
        Params.Owner = *It;
        auto* Station = World->SpawnActor<ATradeStation>(Location, Anchor.Rotator(), Params);
        if (Station) Station->AttachToComponent(Radio, FAttachmentTransformRules::KeepWorldTransform);
        return;
    }
    UE_LOG(LogTemp, Warning, TEXT("Seed radio offline: no warehouse RadioDesk marker"));
}

bool ATradeStation::RequestSeed(FName ResourceId)
{
    if (ResourceId != "Seed_Carrot" && ResourceId != "Seed_Cabbage") return false;
    auto* Season = GetWorld()->GetGameState<AFarmSeason>();
    if ((Season && !Season->Result.IsNone()) || UGameplayStatics::IsGamePaused(this)) return false;
    auto* Inventory = UGameInstance::GetSubsystem<UAshFarmInventorySubsystem>(GetGameInstance());
    return Inventory && Inventory->HasCategory(ResourceId, "Seed") && !Inventory->GetQuantity(ResourceId)
        && Inventory->AddResource(ResourceId, 1) == 1;
}

void ATradeStation::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    auto* PC = Cast<AFarmPlayerController>(Controller);
    if (PC && PC->Terminal) PC->Terminal->Command("SeedRadio");
}
