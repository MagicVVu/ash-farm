#include "PlantBed.h"
#include "ItemFoley.h"
#include "Farmstead.h"
#include "FarmGameMode.h"
#include "FarmPlayerController.h"
#include "ExpeditionLoadout.h"
#include "FarmDisaster.h"

#include "AshFarmInventorySubsystem.h"
#include "FarmEventSubsystem.h"
#include "FarmHighlightComponent.h"
#include "GreenhouseCoverComponent.h"
#include "Engine/GameInstance.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/DataTable.h"
#include "PlantBase.h"
#include "PlantHarvestReceiver.h"

DEFINE_LOG_CATEGORY_STATIC(LogAshFarmCropBed, Log, All);

int32 APlantBed::TotalCount = 0;

namespace
{
    UExpeditionLoadoutComponent* FindGrowersPack(UWorld* World)
    {
        const auto* PC = World ? Cast<AFarmPlayerController>(World->GetFirstPlayerController()) : nullptr;
        return PC ? PC->GetExpeditionLoadout() : nullptr;
    }
}

void APlantBed::OnFarmSelected_Implementation(APlayerController* Controller)
{
    if (HighlightComponent) HighlightComponent->SetHighlighted(true);
    UE_LOG(LogAshFarmCropBed, Display, TEXT("Selected bed %d: watered %d/%d"),
        BedID, Waterings, UPlantBase::WateringsPerCrop);
}

void APlantBed::OnFarmDeselected_Implementation(APlayerController* Controller)
{
    if (HighlightComponent) HighlightComponent->SetHighlighted(false);
}

void APlantBed::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    if (IsValid(CurrentPlant))
    {
        if (CurrentPlant->IsMature())
        {
            HarvestToHand();
        }
        else if (NeedsWater())
        {
            ItemFoley::Irrigate(this);
        }
    }
    else
    {
        // A second interact just after harvesting must not spend a seed
        // while the player is still deciding what to do with the fresh crop.
        if (const auto* Kit = FindGrowersPack(GetWorld()); Kit && Kit->GetHeldCount() > 0) return;
        ItemFoley::Sow(this,SeedRow);
    }
}

APlantBed::APlantBed()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.25f;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    Mesh->SetupAttachment(Root);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> BedMesh(
        TEXT("/Game/PolygonFarm/Meshes/Props/SM_Prop_PlantBox_Large_01.SM_Prop_PlantBox_Large_01"));
    if (BedMesh.Succeeded())
    {
        Mesh->SetStaticMesh(BedMesh.Object);
    }

    CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
    CollisionBox->SetupAttachment(Root);
    CollisionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));

    PlantingPoint = CreateDefaultSubobject<USceneComponent>(TEXT("PlantingPoint"));
    PlantingPoint->SetupAttachment(Root);

    HighlightComponent = CreateDefaultSubobject<UFarmHighlightComponent>(TEXT("HighlightComponent"));
    Condition = CreateDefaultSubobject<UDurabilityComponent>(TEXT("Condition"));
    CreateDefaultSubobject<UFarmProtectionComponent>(TEXT("Protection"));

    CropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CropMesh"));
    CropMesh->SetupAttachment(PlantingPoint);
    CropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CropMesh->SetGenerateOverlapEvents(false);

    if (BedMesh.Succeeded())
    {
        const FBoxSphereBounds Bounds = BedMesh.Object->GetBounds();
        CollisionBox->SetBoxExtent(Bounds.BoxExtent + FVector(10.0f));
        CollisionBox->SetRelativeLocation(Bounds.Origin);
        PlantingPoint->SetRelativeLocation(Bounds.Origin + FVector(0.0f, 0.0f, Bounds.BoxExtent.Z + 20.0f));
    }
    else
    {
        CollisionBox->SetBoxExtent(FVector(100.0f, 150.0f, 40.0f));
        PlantingPoint->SetRelativeLocation(FVector(0.0f, 0.0f, 40.0f));
    }
}

APlantBed::~APlantBed() = default;

void APlantBed::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    // Blueprint subclasses may already supply their own PolygonFarm display mesh.
    TArray<UStaticMeshComponent*> MeshComponents;
    GetComponents<UStaticMeshComponent>(MeshComponents);
    bool bHasBlueprintDisplayMesh = false;
    for (UStaticMeshComponent* Component : MeshComponents)
    {
        if (Component != Mesh && Component != CropMesh && Component && Component->GetStaticMesh())
        {
            bHasBlueprintDisplayMesh = true;
            break;
        }
    }
    Mesh->SetVisibility(!bHasBlueprintDisplayMesh);
    RefreshSoilState();
}

void APlantBed::BeginPlay()
{
    // Apply after loading the Blueprint/placed instance's overlap profile.
    CollisionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Super::BeginPlay();
    RefreshSoilState();
    ++TotalCount;
    bCountedInPlay = true;
    UE_LOG(LogTemp, Log, TEXT("PlantBed %d ready: fertility %.1f, moisture %.1f, radiation %.1f"),
        BedID, SoilFertility, Moisture, RadiationLevel);
    if (bPlantOnBeginPlay)
    {
        StartCrop(SeedRow, true, true);
    }
}

void APlantBed::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (OnDisplayChanged.IsBound())
    {
        const int32 Reading = FMath::RoundToInt(GetMoisture()) + 101*Waterings
            + 303*(CurrentPlant ? FMath::RoundToInt(CurrentPlant->GetProgress()*100) + 1 : 0);
        if (Reading != LastReading)
        {
            LastReading=Reading;
            OnDisplayChanged.Broadcast();
        }
    }

    if (IsValid(CurrentPlant))
    {
        AdvancePlantGrowth(DeltaTime);
    }
    // Keep M01's optional demonstration compatible on beds without a real crop.
    else if (bSimulateGrowth && Moisture > KINDA_SMALL_NUMBER && GrowthProgress < 100.0f)
    {
        GrowthProgress = FMath::Clamp(
            GrowthProgress + BaseGrowthPerSecond * GetGrowthSpeedMultiplier() * DeltaTime,
            0.0f, 100.0f);
        if (GrowthProgress >= 100.0f)
        {
            UE_LOG(LogTemp, Log, TEXT("PlantBed %d growth demonstration reached 100%%"), BedID);
        }
    }
}

void APlantBed::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    CurrentPlant = nullptr;
    if (bCountedInPlay)
    {
        --TotalCount;
        bCountedInPlay = false;
    }
    Super::EndPlay(EndPlayReason);
}

float APlantBed::GetDurability() const
{
    return Condition->GetDurability();
}

float APlantBed::GetSoilFertility() const
{
    return SoilFertility;
}

void APlantBed::SetSoilFertility(float Fertility)
{
    SoilFertility = FMath::Clamp(Fertility, 0.0f, FMath::Max(1.0f, MaxFertility));
    RefreshSoilState();
}

float APlantBed::GetMoisture() const
{
    return Moisture;
}

float APlantBed::GetRemainingMoistureCapacity() const
{
    if (IsValid(CurrentPlant) || !IsOperational() || !FMath::IsFinite(Moisture) || !FMath::IsFinite(MaxMoisture)
        || Moisture < 0.0f || MaxMoisture < 1.0f)
    {
        return 0.0f;
    }

    return FMath::Max(0.0f, MaxMoisture - Moisture);
}

float APlantBed::ApplyWater(float Amount)
{
    if (!FMath::IsFinite(Amount) || Amount <= 0.0f)
    {
        return 0.0f;
    }

    const float AddedMoisture = FMath::Min(Amount, GetRemainingMoistureCapacity());
    if (AddedMoisture <= 0.0f)
    {
        return 0.0f;
    }

    const float PreviousMoisture = Moisture;
    Moisture = FMath::Clamp(PreviousMoisture + AddedMoisture, 0.0f, MaxMoisture);
    return Moisture - PreviousMoisture;
}

float APlantBed::GetGrowthSpeedMultiplier() const
{
    const auto* Cover = FindComponentByClass<UGreenhouseCoverComponent>();
    return IsValid(Cover) && Cover->IsRegistered() && Cover->IsActive()
        ? FMath::Max(1.f, Cover->GrowthMultiplier) : 1.f;
}

FText APlantBed::GetSoilQualityText() const
{
    switch (SoilQuality)
    {
    case ESoilQuality::Poor:
        return NSLOCTEXT("AshFarmSoil", "Poor", "Poor");
    case ESoilQuality::Normal:
        return NSLOCTEXT("AshFarmSoil", "Normal", "Normal");
    case ESoilQuality::Fertile:
        return NSLOCTEXT("AshFarmSoil", "Fertile", "Rich");
    default:
        return NSLOCTEXT("AshFarmSoil", "Unknown", "Unknown");
    }
}

void APlantBed::RefreshSoilState()
{
    MaxFertility = FMath::Max(1.0f, MaxFertility);
    MaxMoisture = FMath::Max(1.0f, MaxMoisture);
    SoilFertility = FMath::Clamp(SoilFertility, 0.0f, MaxFertility);
    Moisture = FMath::Clamp(Moisture, 0.0f, MaxMoisture);
    RadiationLevel = FMath::Max(0.0f, RadiationLevel);
    Toxicity = FMath::Max(0.0f, Toxicity);

    const ESoilQuality PreviousQuality = SoilQuality;
    if (SoilFertility < 30.0f)
    {
        SoilQuality = ESoilQuality::Poor;
    }
    else if (SoilFertility >= 70.0f)
    {
        SoilQuality = ESoilQuality::Fertile;
    }
    else
    {
        SoilQuality = ESoilQuality::Normal;
    }

    if (PreviousQuality != SoilQuality && GetWorld() && GetWorld()->IsGameWorld())
    {
        UE_LOG(LogTemp, Log, TEXT("PlantBed %d soil changed to %s (fertility %.1f)"),
            BedID, *GetSoilQualityText().ToString(), SoilFertility);
    }
}

int32 APlantBed::GetTotalCount()
{
    return TotalCount;
}

bool APlantBed::CanRunCropOperation() const
{
    return GetWorld() && GetWorld()->IsGameWorld() && !IsActorBeingDestroyed();
}

bool APlantBed::PlantSeed(FName RowName)
{
    return StartCrop(RowName,true);
}

void APlantBed::PlantEstateCrop(FName RowName)
{
    if (ActorHasTag("ProductionField") && !ActorHasTag("EstateSeeded") && StartCrop(RowName, false, true))
    {
        Tags.Add("EstateSeeded");
    }
}

bool APlantBed::StartCrop(FName RowName, bool bFromStock, bool bStarter)
{
    if (!CanRunCropOperation() || bCropOperationInProgress || IsValid(CurrentPlant))
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d PlantSeed rejected: requires a free runtime bed"), BedID);
        return false;
    }
    TGuardValue<bool> Guard(bCropOperationInProgress, true);
    if (RowName.IsNone() || !IsValid(PlantConfigTable) || PlantConfigTable->GetRowStruct() != FPlantConfig::StaticStruct())
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d PlantSeed rejected: invalid table or row name"), BedID);
        return false;
    }
    const FPlantConfig* Config = PlantConfigTable->FindRow<FPlantConfig>(RowName, TEXT("M03 PlantSeed"), false);
    FString Reason;
    if (!Config || !UPlantBase::ValidateConfig(*Config, Reason))
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d PlantSeed %s rejected: %s"), BedID, *RowName.ToString(),
            Config ? *Reason : TEXT("UnknownRow"));
        return false;
    }
    UAshFarmInventorySubsystem* Inventory = UGameInstance::GetSubsystem<UAshFarmInventorySubsystem>(GetGameInstance());
    const FName SeedId = Config->SeedItemId;
    if (!Inventory || !Inventory->HasCategory(SeedId, TEXT("Seed"))
        || !Inventory->HasCategory(Config->HarvestItemId, TEXT("Harvest")))
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d PlantSeed rejected: unregistered seed or harvest for %s"), BedID, *RowName.ToString());
        return false;
    }
    if (bFromStock && Inventory->GetQuantity(SeedId) < 1)
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d PlantSeed rejected: missing seed %s"), BedID, *SeedId.ToString());
        return false;
    }

    // Load and validate all three assets before changing the bed.
    if (!Config->SeedlingMesh.LoadSynchronous() || !Config->GrowingMesh.LoadSynchronous() || !Config->MatureMesh.LoadSynchronous())
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d PlantSeed rejected: missing stage mesh"), BedID);
        return false;
    }
    UPlantBase* Plant = NewObject<UPlantBase>(this, Config->PlantClass);
    if (!Plant || !Plant->Initialize(RowName, *Config))
    {
        return false;
    }
    // Stock listeners run synchronously. They must see the new crop and cannot operate on this bed again.
    CurrentPlant = Plant;
    if (bFromStock && Inventory->RemoveResource(SeedId, 1) != 1)
    {
        CurrentPlant = nullptr;
        return false;
    }
    // The six existing fields start at the second watering. A new seed
    // always starts dry, even if the empty soil was rinsed before planting.
    Waterings = bStarter ? 1 : 0;
    Moisture = 0.f;
    if (bStarter) Plant->Grow(Config->GrowthSeconds, Waterings);
    bSimulateGrowth = false;
    GrowthProgress = 0.0f;
    DisplayedCropStage = INDEX_NONE;
    UpdateCropVisual();
    UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d planted %s (seed %s)"), BedID,
        *RowName.ToString(), *SeedId.ToString());
    return true;
}

bool APlantBed::NeedsWater() const
{
    return IsValid(CurrentPlant) && Waterings < UPlantBase::WateringsPerCrop
        && CurrentPlant->GetProgress() >= float(Waterings) / UPlantBase::WateringsPerCrop;
}

bool APlantBed::WaterFromPack()
{
    if (!CanRunCropOperation() || bCropOperationInProgress || !NeedsWater()) return false;
    auto* Kit = FindGrowersPack(GetWorld());
    TGuardValue<bool> Guard(bCropOperationInProgress, true);
    if (!Kit || !Kit->SpendBottle()) return false;
    ++Waterings;
    Moisture = MaxMoisture;
    OnDisplayChanged.Broadcast();
    return true;
}

void APlantBed::AdvancePlantGrowth(float DeltaSeconds)
{
    if (!CanRunCropOperation() || bCropOperationInProgress || !IsValid(CurrentPlant)
        || CurrentPlant->IsMature() || NeedsWater()) return;

    const float PreviousProgress = CurrentPlant->GetProgress();
    CurrentPlant->Grow(DeltaSeconds * GetGrowthSpeedMultiplier(), Waterings);
    const float Remaining = Waterings - CurrentPlant->GetProgress() * UPlantBase::WateringsPerCrop;
    Moisture = FMath::Clamp(Remaining, 0.f, 1.f) * MaxMoisture;
    // The preceding tick can already round to 50% or 100% on the display.
    // Refresh once more when the actionable state actually changes.
    if (NeedsWater() || CurrentPlant->IsMature()) LastReading = INDEX_NONE;
    UpdateCropVisual();

    if (PreviousProgress < 1.0f && CurrentPlant->IsMature())
    {
        if (UFarmEventSubsystem* Events = GetWorld()->GetSubsystem<UFarmEventSubsystem>())
        {
            FFarmEvent Event;
            Event.Tag = FarmEvents::CropMatured();
            Event.Source = this;
            Event.BedId = BedID;
            Event.ItemId = CurrentPlant->GetYield().CropRow;
            Event.PreviousValue = PreviousProgress;
            Event.Value = CurrentPlant->GetProgress();
            Events->Publish(Event);
        }
    }
}

void APlantBed::UpdateCropVisual()
{
    if (!IsValid(CurrentPlant))
    {
        CropMesh->SetStaticMesh(nullptr);
        Farmstead::Refresh(this,nullptr);
        DisplayedCropStage = INDEX_NONE;
        return;
    }
    const int32 Stage = CurrentPlant->GetVisualStage();
    if (Stage != DisplayedCropStage)
    {
        const FPlantConfig& Config = CurrentPlant->GetConfig();
        CropMesh->SetStaticMesh(CurrentPlant->GetStageMesh().LoadSynchronous());
        CropMesh->SetRelativeScale3D(Config.MeshScale);
        CropMesh->SetRelativeLocation(Config.MeshOffset);
        CropMesh->SetVisibility(!ActorHasTag("ProductionField"));
        Farmstead::Refresh(this,CropMesh->GetStaticMesh());
        DisplayedCropStage = Stage;
    }
}

bool APlantBed::Harvest(UObject* Receiver)
{
    if (!CanRunCropOperation() || bCropOperationInProgress || !IsValid(CurrentPlant) || !CurrentPlant->IsMature())
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d Harvest rejected: no mature crop or operation in progress"), BedID);
        return false;
    }
    auto* Hand = Cast<UExpeditionLoadoutComponent>(Receiver);
    if (!IsValid(Receiver) || (!Hand && !Receiver->GetClass()->ImplementsInterface(UPlantHarvestReceiver::StaticClass()))
        || (Receiver->GetWorld() && Receiver->GetWorld() != GetWorld()))
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d Harvest rejected: invalid receiver"), BedID);
        return false;
    }
    TGuardValue<bool> Guard(bCropOperationInProgress, true);
    const FPlantYield Yield = CurrentPlant->GetYield();
    const bool Accepted = Hand ? Hand->TakeInHand(Yield.ItemId, Yield.Amount)
                               : IPlantHarvestReceiver::Execute_TryReceiveHarvest(Receiver, Yield);
    if (!Accepted)
    {
        UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d Harvest rejected by receiver; mature crop retained"), BedID);
        return false;
    }
    CurrentPlant = nullptr;
    Waterings = 0;
    Moisture = 0.f;
    UpdateCropVisual();
    if (Hand || Receiver->IsA<UAshFarmInventorySubsystem>())
        if (auto* Mode=GetWorld()->GetAuthGameMode<AFarmGameMode>()) Mode->Record(Yield.Amount,0,0);
    OnDisplayChanged.Broadcast();
    UE_LOG(LogAshFarmCropBed, Log, TEXT("Bed %d Harvest delivered %s x%d; bed cleared"), BedID, *Yield.ItemId.ToString(), Yield.Amount);
    return true;
}

void APlantBed::DebugPlantSeed()
{
    PlantSeed(SeedRow);
}

bool APlantBed::HarvestToHand()
{
    return Harvest(FindGrowersPack(GetWorld()));
}

#if WITH_DEV_AUTOMATION_TESTS
void APlantBed::DebugMatureCrop()
{
    if (!IsValid(CurrentPlant)) return;
    Waterings = UPlantBase::WateringsPerCrop;
    AdvancePlantGrowth(CurrentPlant->GetConfig().GrowthSeconds);
}
#endif

bool APlantBed::HarvestToWarehouse()
{
    return Harvest(UGameInstance::GetSubsystem<UAshFarmInventorySubsystem>(GetGameInstance()));
}

void APlantBed::DebugHarvestToWarehouse()
{
    HarvestToWarehouse();
}

void APlantBed::DebugAdvanceGrowth()
{
    if (CanRunCropOperation())
    {
        AdvancePlantGrowth(DebugGrowthSeconds);
    }
}

void APlantBed::DebugHarvest()
{
    Harvest(DebugHarvestReceiver);
}
