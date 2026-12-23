#include "ExpeditionCache.h"
#include "CitySupplies.h"
#include "AshFarmFoley.h"
#include "ItemFoley.h"
#include "Engine/GameInstance.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ExpeditionLoadout.h"
#include "FarmHighlightComponent.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AExpeditionCache::AExpeditionCache()
{
    PrimaryActorTick.bCanEverTick=false;
    USceneComponent* Root=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    Mesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SupplyCache"));
    Mesh->SetupAttachment(Root);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Crate(TEXT("/Game/PolygonFarm/Meshes/Props/SM_Prop_Crate_01.SM_Prop_Crate_01"));
    if (Crate.Succeeded()) Mesh->SetStaticMesh(Crate.Object);
    // Imported crates may lack simple collision. Give every pickup a dependable
    // aim volume and place its base on the ground, regardless of mesh pivot.
    const FBox Bounds=Crate.Succeeded()?Crate.Object->GetBoundingBox():FBox(FVector(-40),FVector(40));
    const FVector Offset(0,0,Bounds.GetExtent().Z*.82);
    Mesh->SetRelativeScale3D(FVector(.82f));
    Mesh->SetRelativeLocation(Offset-Bounds.GetCenter()*.82);
    auto* Pickup=CreateDefaultSubobject<UBoxComponent>(TEXT("PickupBounds"));
    Pickup->SetupAttachment(Root);
    Pickup->SetRelativeLocation(Offset);
    Pickup->InitBoxExtent(Bounds.GetExtent()*.82+FVector(2));
    Pickup->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Pickup->SetCollisionObjectType(ECC_WorldDynamic);
    Pickup->SetCollisionResponseToAllChannels(ECR_Ignore);
    Pickup->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Pickup->SetGenerateOverlapEvents(false);
    Pickup->SetCanEverAffectNavigation(false);
    auto* Highlight=CreateDefaultSubobject<UFarmHighlightComponent>(TEXT("Highlight"));
    (void)Highlight;
    Tags.Add(TEXT("CombatLoot"));
}

void AExpeditionCache::Configure(FName Id,const TArray<FCombatLootEntry>& Entries,float RestockSeconds)
{
    CacheId=Id;
    Contents=Entries;
    bCollected=Contents.IsEmpty();
    RestockInterval=RestockSeconds;
    ReadyAt=0.;
    if (RestockInterval>0.f && !Lamp) BuildLocker();
}

void AExpeditionCache::BuildLocker()
{
    auto* Pickup=FindComponentByClass<UBoxComponent>();
    if (!Pickup) return;
    const FVector Extent=Pickup->GetUnscaledBoxExtent();
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Steel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/0_/Farmstead/M_steel.M_steel"));
    auto* Brass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/0_/Farmstead/M_brass.M_brass"));
    auto* Cyan=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/0_/Warehouse/Greyline/Materials/M_circuit_cyan.M_circuit_cyan"));
    auto Panel=[this,Cube](FVector Position,FVector Size,UMaterialInterface* Material)
    {
        auto* Part=NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(GetRootComponent());
        Part->SetStaticMesh(Cube);
        Part->SetMaterial(0,Material);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetRelativeLocation(Position);
        Part->SetRelativeScale3D(Size/100.);
        Part->RegisterComponent();
        return Part;
    };
    Panel(FVector(0,0,Extent.Z*2),FVector(Extent.X*2,Extent.Y*2,6),Steel);
    for (int Sign:{-1,1})
    {
        Panel(FVector(0,Sign*Extent.Y*.78,Extent.Z),FVector(Extent.X*2+2,5,Extent.Z*2+7),Brass);
        Panel(FVector(Sign*Extent.X,0,Extent.Z),FVector(3,Extent.Y*1.35,Extent.Z*.85),Steel);
        auto* Label=NewObject<UTextRenderComponent>(this);
        Label->SetupAttachment(GetRootComponent());
        Label->SetRelativeLocation(FVector(Sign*(Extent.X+1.8),0,Extent.Z));
        Label->SetRelativeRotation(FRotator(0,Sign<0?180:0,0));
        Label->SetText(FText::FromString(TEXT("ARMORY")));
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetVerticalAlignment(EVRTA_TextCenter);
        Label->SetWorldSize(Extent.Y*.24f);
        Label->RegisterComponent();
    }
    Lamp=Panel(FVector(0,0,Extent.Z*2+3.5),FVector(Extent.X*2+4,Extent.Y*.28,3),Cyan);
}

float AExpeditionCache::RestockRemaining() const
{
    return GetWorld()?FMath::Max(0.f,float(ReadyAt-GetWorld()->GetTimeSeconds())):0.f;
}

void AExpeditionCache::OnFarmSelected_Implementation(APlayerController* Controller)
{
    if (auto* H=FindComponentByClass<UFarmHighlightComponent>()) H->SetHighlighted(true);
}

void AExpeditionCache::OnFarmDeselected_Implementation(APlayerController* Controller)
{
    if (auto* H=FindComponentByClass<UFarmHighlightComponent>()) H->SetHighlighted(false);
}

void AExpeditionCache::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    if (bCollected || !IsValid(Controller)) return;
    auto* PC=Cast<AFarmPlayerController>(Controller);
    auto* Loadout=PC ? PC->GetExpeditionLoadout() : nullptr;
    if (!Loadout || Loadout->IsDowned() || PC->IsDriving() || PC->IsJetpackActive()) return;
    if (RestockRemaining()>0.f)
    {
        if (PC->Terminal) PC->Terminal->Notify(FString::Printf(TEXT("Armory restocks in %d s"),FMath::CeilToInt(RestockRemaining())));
        return;
    }
    TArray<FString> Received;
    FName Picked;
    for (int32 Index=Contents.Num()-1;Index>=0;--Index)
    {
        auto& Entry=Contents[Index];
        if (CacheId=="CityMaterials" && (!PC->Exploring() || !PC->GetPawn() ||
            FVector::Dist(GetActorLocation(),PC->GetPawn()->GetActorLocation())>550)) return;
        const bool Hand=FCitySupplyInfo::FindFood(Entry.ResourceId)!=nullptr;
        const int32 Accepted=Hand
            ? (Loadout->TakeInHand(Entry.ResourceId,Entry.Quantity)?Entry.Quantity:0)
            : Loadout->Loot(Entry.ResourceId,Entry.Quantity);
        if (Accepted>0)
        {
            Received.Add(FString::Printf(TEXT("%s +%d"),*Entry.DisplayName.ToString(),Accepted));
            // Food already plays its own pickup in TakeInHand.
            if (!Hand && (Picked.IsNone() || Entry.Kind!=ECombatLootKind::Weapon)) Picked=Entry.ResourceId;
        }
        // The locker keeps its recipe. One-shot drops retain only unclaimed
        // cargo and never leave an already owned weapon blocking collection.
        if (RestockInterval>0.f) continue;
        Entry.Quantity-=Accepted;
        if (Entry.Quantity<=0 || Entry.Kind==ECombatLootKind::Weapon) Contents.RemoveAt(Index);
    }
    if (PC->Terminal) PC->Terminal->Notify(Received.IsEmpty()?FString(TEXT("No room or already equipped")):FString::Join(Received,TEXT("  /  ")));
    if (!Received.IsEmpty())
    {
        UAshFarmFoley::At(this,"CrateOpen",GetActorLocation(),.54f);
        ItemFoley::Pick(Loadout,Picked);
    }
    if (RestockInterval>0.f && !Received.IsEmpty())
    {
        ReadyAt=GetWorld()->GetTimeSeconds()+RestockInterval;
        if (Lamp) Lamp->SetVisibility(false);
        FTimerHandle Timer;
        GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(this,[this]()
        {
            if (Lamp) Lamp->SetVisibility(true);
        }),RestockInterval,false);
    }
    if (Contents.IsEmpty())
    {
        bCollected=true;
        SetActorHiddenInGame(true);
        SetActorEnableCollision(false);
    }
}
