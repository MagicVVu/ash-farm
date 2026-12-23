#include "AshFarmWarehouse.h"
#include "CitySupplies.h"
#include "ExpeditionLoadout.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"

#include "AshFarmInventorySubsystem.h"
#include "FarmHighlightComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#if WITH_EDITOR
#include "Engine/BlueprintGeneratedClass.h"
#endif
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogAshFarmWarehouse, Log, All);

AAshFarmWarehouse::AAshFarmWarehouse()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

    WarehouseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarehouseMesh"));
    WarehouseMesh->SetupAttachment(GetRootComponent());

    AccessZone = CreateDefaultSubobject<UBoxComponent>(TEXT("AccessZone"));
    AccessZone->SetupAttachment(GetRootComponent());
    AccessZone->InitBoxExtent(FVector(60.0f, 60.0f, 70.0f));
    AccessZone->SetRelativeLocation(FVector(0.0f, 0.0f, 70.0f));
    AccessZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    AccessZone->SetCollisionResponseToAllChannels(ECR_Ignore);
    AccessZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    AccessZone->SetGenerateOverlapEvents(false);
    HighlightComponent = CreateDefaultSubobject<UFarmHighlightComponent>(TEXT("HighlightComponent"));

    TerminalScreen = CreateDefaultSubobject<UWidgetComponent>(TEXT("TerminalScreen"));
    TerminalScreen->SetupAttachment(GetRootComponent());
    TerminalScreen->SetWidgetSpace(EWidgetSpace::World);
    TerminalScreen->SetPivot(FVector2D::ZeroVector);
    TerminalScreen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TerminalScreen->SetGenerateOverlapEvents(false);
    TerminalScreen->SetWindowFocusable(false);
    TerminalScreen->SetManuallyRedraw(true);
    TerminalScreen->SetVisibility(false);
}

void AAshFarmWarehouse::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (WarehouseMesh->ComponentHasTag(TEXT("Shell")))
    {
        WarehouseMesh->SetStaticMesh(nullptr);
        WarehouseMesh->ComponentTags.Remove(TEXT("Shell"));
    }
    if (StationParts.IsEmpty())
    {
        return;
    }

    // Construction-script components are serialized with placed actors and replaced on reconstruction.
    auto AttachPart = [this](USceneComponent* Component, const FVector& Location, USceneComponent* Parent = nullptr)
    {
        Component->CreationMethod = EComponentCreationMethod::UserConstructionScript;
        Component->SetupAttachment(Parent ? Parent : GetRootComponent());
        Component->SetRelativeLocation(Location);
        Component->RegisterComponent();
    };
    TMap<FName, UStaticMeshComponent*> PartComponents;
    for (const FAshFarmStationPart& Part : StationParts)
    {
        if (!Part.Mesh)
        {
            continue;
        }
        if (Part.PartId == TEXT("Shell"))
        {
            WarehouseMesh->SetStaticMesh(Part.Mesh);
            WarehouseMesh->SetRelativeLocation(Part.Location);
            WarehouseMesh->ComponentTags.AddUnique(Part.PartId);
            WarehouseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            PartComponents.Add(Part.PartId, WarehouseMesh);
            continue;
        }
        UStaticMeshComponent* Visual = NewObject<UStaticMeshComponent>(this);
        Visual->SetStaticMesh(Part.Mesh);
        Visual->ComponentTags.Add(Part.PartId);
        Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Visual->SetGenerateOverlapEvents(false);
        if (Part.PartId.ToString().StartsWith(TEXT("Stock_")))
        {
            Visual->SetVisibility(false);
        }
        AttachPart(Visual, Part.Location);
        PartComponents.Add(Part.PartId, Visual);
    }
    for (const FAshFarmStationBlocker& Blocker : StationBlockers)
    {
        UBoxComponent* Solid = NewObject<UBoxComponent>(this);
        Solid->SetBoxExtent(Blocker.Extent, false);
        Solid->SetCollisionProfileName(TEXT("BlockAll"));
        Solid->SetGenerateOverlapEvents(false);
        UStaticMeshComponent* Part = PartComponents.FindRef(Blocker.PartId);
        const FVector LocalCenter = Part ? Blocker.Center - Part->GetRelativeLocation() : Blocker.Center;
        AttachPart(Solid, LocalCenter, Part);
    }
    for (const TPair<FName, FVector>& Marker : StationMarkers)
    {
        if (Marker.Key == TEXT("Access") || Marker.Key == TEXT("WarmLight") || Marker.Key == TEXT("CoolLight"))
        {
            continue;
        }
        USceneComponent* Point = NewObject<USceneComponent>(this);
        Point->ComponentTags.Add(Marker.Key);
        AttachPart(Point, Marker.Value);
    }
    if (const FVector* Access = StationMarkers.Find(TEXT("Access")))
    {
        AccessZone->ComponentTags.AddUnique(TEXT("Access"));
        AccessZone->SetRelativeLocation(*Access);
    }

    const FVector* TopLeft = StationMarkers.Find(TEXT("Screen"));
    const FVector* TopRight = StationMarkers.Find(TEXT("ScreenRight"));
    const FVector* BottomLeft = StationMarkers.Find(TEXT("ScreenBottom"));
    if (TopLeft && TopRight && BottomLeft)
    {
        const FVector Across = *TopRight - *TopLeft;
        const FVector Down = *BottomLeft - *TopLeft;
        if (Across.Size() > 1 && Down.Size() > 1)
        {
            // WidgetComponent draws right along local -Y, down along -Z, and faces +X.
            const FRotator Rotation = FRotationMatrix::MakeFromYZ(-Across, -Down).Rotator();
            const float Scale = Across.Size() / 640.f;
            TerminalScreen->SetRelativeLocationAndRotation(*TopLeft + Rotation.Vector() * .4f, Rotation);
            TerminalScreen->SetRelativeScale3D(FVector(Scale));
            TerminalScreen->SetDrawSize(FVector2D(640, FMath::Max(1, FMath::RoundToInt(Down.Size() / Scale))));
            TerminalScreen->SetVisibility(true);
        }
    }

    auto AddLight = [&](FName Name, const FColor& Color, float Lumens)
    {
        if (const FVector* Location = StationMarkers.Find(Name))
        {
            UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
            Light->ComponentTags.Add(Name);
            Light->SetLightColor(Color);
            Light->SetIntensityUnits(ELightUnits::Lumens);
            Light->SetIntensity(Lumens);
            Light->SetAttenuationRadius(400.f);
            Light->SetCastShadows(false);
            AttachPart(Light, *Location);
        }
    };
    AddLight(TEXT("WarmLight"), FColor(255, 195, 136), 600.f);
    AddLight(TEXT("CoolLight"), FColor(170, 217, 255), 750.f);
}

void AAshFarmWarehouse::RebuildStationLayout()
{
#if WITH_EDITOR
    if (HasAnyFlags(RF_ClassDefaultObject))
    {
        // Editor scripting changes native defaults after BP compilation. Refresh the
        // optimized copy list so the first actor receives them in this same session.
        if (UBlueprintGeneratedClass* BPClass = Cast<UBlueprintGeneratedClass>(GetClass()))
        {
            BPClass->UpdateCustomPropertyListForPostConstruction();
        }
        return;
    }
    RerunConstructionScripts();
#endif
}

void AAshFarmWarehouse::BeginPlay()
{
    Super::BeginPlay();
    // Hide small interior fittings at long range, preserving the visual state used by
    // inventory callbacks and the independent collision/interaction components.
    TInlineComponentArray<UStaticMeshComponent*> Fittings(this);
    auto* Supplies=GetWorld()->GetSubsystem<UCitySupplies>();
    for (auto* Fitting:Fittings)
    {
        if (Fitting->ComponentTags.IsEmpty()) continue;
        // Placed warehouses still serialize the original shelf mesh tags.
        FString Id=Fitting->ComponentTags[0].ToString();
        if (Id.StartsWith(TEXT("Stock_Wood_")))
        {
            Id.ReplaceInline(TEXT("Stock_Wood_"),TEXT("Stock_Materials_"));
            Fitting->ComponentTags[0]=FName(*Id);
        }
        // In the display model only 20 cm separate the service door and the
        // filter blower. Turn both pieces in place towards the rear aisle.
        const bool Door=Id==TEXT("ServiceLockerDoor");
        if (Supplies && (Door || Id==TEXT("ServiceLocker")))
        {
            const FVector Center(820,-382,0);
            const FRotator Turn(0,180,0);
            Fitting->SetMobility(EComponentMobility::Movable);
            Fitting->SetRelativeLocationAndRotation(
                Center+Turn.RotateVector(Fitting->GetRelativeLocation()-Center),Turn);
            if (Door)
            {
                // The blower casts the whole rear aisle into shadow even at noon.
                auto* TaskLight=NewObject<UPointLightComponent>(this);
                TaskLight->SetupAttachment(GetRootComponent());
                TaskLight->SetRelativeLocation(Center+FVector(-26,-101,173));
                TaskLight->SetIntensityUnits(ELightUnits::Lumens);
                TaskLight->SetIntensity(175.f);
                TaskLight->SetLightColor(FColor(255,215,163));
                TaskLight->SetAttenuationRadius(198.f);
                TaskLight->SetCastShadows(false);
                TaskLight->RegisterComponent();
            }
        }
        if (Supplies && Id==TEXT("SortingBench"))
        {
            const FTransform Tray(FRotator(0,90,0),FVector(-88,376,59));
            Supplies->PlaceStorage(this,Tray*GetActorTransform(),{77,32},false,ECitySupply::Crackers,1);
        }
        // interior.py exports the six trays at their slide pivots and the
        // service door at its hinge. Use those meshes, including their pulls.
        if (Supplies && (Id.Contains(TEXT("SeedDrawer")) || Door))
        {
            FVector Pivot=Fitting->GetRelativeLocation();
            if (!Door)
            {
                Pivot.Y=-533; // The display model leaves the top carrot tray ajar.
                Fitting->SetMobility(EComponentMobility::Movable);
                Fitting->SetRelativeLocation(Pivot);
            }
            const FVector Center=Pivot+(Door?FVector(-38,2,0):FVector(0,43,0));
            const FTransform Face(FRotator(0,Door?90:-90,0),Center);
            const auto Seed=Id.StartsWith(TEXT("Carrot"))?ECitySupply::CarrotSeed:ECitySupply::CabbageSeed;
            Supplies->PlaceStorage(this,Face*GetActorTransform(),Door?FVector2D(78,125):FVector2D(201,25),
                Door,Door?ECitySupply::Medkit:Seed,Id.EndsWith(TEXT("Top"))?2:1,Fitting);
        }
        if (Id.StartsWith(TEXT("Stock_")) || Id.Contains(TEXT("SeedDrawer")) ||
            Id==TEXT("DispatchFiles") || Id==TEXT("MaintenanceBench") || Id==TEXT("DockReadout") ||
            Id==TEXT("SortingBench")) Fitting->SetCullDistance(10500.f);
    }
    if (UAshFarmInventorySubsystem* Inventory = GetInventory())
    {
        BoundInventory = Inventory;
        Inventory->OnStockChanged.AddUniqueDynamic(this, &AAshFarmWarehouse::OnStationStockChanged);
        Inventory->OnCapacityChanged.AddUniqueDynamic(this, &AAshFarmWarehouse::OnStationCapacityChanged);
        RefreshStationDisplay();
    }
}

void AAshFarmWarehouse::EndPlay(const EEndPlayReason::Type Reason)
{
    if (UAshFarmInventorySubsystem* Inventory = BoundInventory.Get())
    {
        Inventory->OnStockChanged.RemoveDynamic(this, &AAshFarmWarehouse::OnStationStockChanged);
        Inventory->OnCapacityChanged.RemoveDynamic(this, &AAshFarmWarehouse::OnStationCapacityChanged);
    }
    BoundInventory.Reset();
    ReadoutBlock.Reset();
    Super::EndPlay(Reason);
}

FText AAshFarmWarehouse::GetTerminalReadout() const
{
    return ReadoutBlock.IsValid() ? ReadoutBlock->GetText() : FText::GetEmpty();
}

void AAshFarmWarehouse::OnStationStockChanged(FName ResourceId, int32 NewQuantity, int32 Delta)
{
    RefreshStationDisplay();
}

void AAshFarmWarehouse::OnStationCapacityChanged(int32 NewCapacity)
{
    RefreshStationDisplay();
}

void AAshFarmWarehouse::RefreshStationDisplay()
{
    const UAshFarmInventorySubsystem* Inventory = BoundInventory.Get();
    if (!Inventory)
    {
        return;
    }

    TInlineComponentArray<UStaticMeshComponent*> Meshes(this);
    for (UStaticMeshComponent* Visual : Meshes)
    {
        for (const FName& Tag : Visual->ComponentTags)
        {
            const FString Id = Tag.ToString();
            FString Resource, Level;
            if (Id.StartsWith(TEXT("Stock_")) && Id.Mid(6).Split(TEXT("_"), &Resource, &Level, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
            {
                const int32 Threshold = Level == TEXT("1") ? 1 : Level == TEXT("2") ? 4 : Level == TEXT("3") ? 10 : MAX_int32;
                Visual->SetVisibility(Inventory->GetQuantity(FName(*Resource)) >= Threshold);
                break;
            }
        }
    }
    if (!TerminalScreen->IsVisible() || !FSlateApplication::IsInitialized())
    {
        return;
    }
    FString Readout = FText::Format(NSLOCTEXT("AshFarm", "StationCapacity", "Storage  {0} / {1}"),
        FText::AsNumber(Inventory->GetUsedCapacity()), FText::AsNumber(Inventory->GetCapacity())).ToString();
    for (const FAshFarmInventoryEntry& Entry : Inventory->GetEntries(NAME_None, true))
    {
        Readout.Appendf(TEXT("\n%s   %d"),
            Entry.DisplayName.IsEmpty() ? *Entry.ResourceId.ToString() : *Entry.DisplayName.ToString(), Entry.Quantity);
    }
    if (!ReadoutBlock.IsValid())
    {
        TerminalScreen->SetSlateWidget(
            SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.015f, .045f, .051f, 1))
            .Padding(8)
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                [
                    SAssignNew(ReadoutBlock, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 24))
                    .ColorAndOpacity(FLinearColor(.82f, 1.f, .90f))
                ]
            ]);
    }
    ReadoutBlock->SetText(FText::FromString(Readout));
    TerminalScreen->RequestRedraw();
}

void AAshFarmWarehouse::OnFarmSelected_Implementation(APlayerController* Controller)
{
    if (HighlightComponent) HighlightComponent->SetHighlighted(true);
    UE_LOG(LogAshFarmWarehouse, Display, TEXT("Selected warehouse %s"), *GetName());
}

void AAshFarmWarehouse::OnFarmDeselected_Implementation(APlayerController* Controller)
{
    if (HighlightComponent) HighlightComponent->SetHighlighted(false);
}

void AAshFarmWarehouse::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    if (auto* PC=Cast<AFarmPlayerController>(Controller); PC && PC->Exploring())
    {
        const int32 Accepted=PC->GetExpeditionLoadout() ? PC->GetExpeditionLoadout()->DepositAll(GetInventory()) : 0;
        UE_LOG(LogAshFarmWarehouse,Display,TEXT("Expedition return deposited %d units; warehouse %d/%d"),
            Accepted,GetInventory()?GetInventory()->GetUsedCapacity():0,GetInventory()?GetInventory()->GetCapacity():0);
        if (PC->Terminal) PC->Terminal->Notify(Accepted>0 ? FString::Printf(TEXT("Stored %d units at base"),Accepted) : TEXT("Pack empty or storage full"));
        return;
    }
    PrintInventory();
}

UAshFarmInventorySubsystem* AAshFarmWarehouse::GetInventory() const
{
    if (IsActorBeingDestroyed() || !GetWorld() || !GetWorld()->IsGameWorld())
    {
        return nullptr;
    }
    return UGameInstance::GetSubsystem<UAshFarmInventorySubsystem>(GetGameInstance());
}

bool AAshFarmWarehouse::TryReceiveHarvest_Implementation(const FPlantYield& Yield)
{
    UAshFarmInventorySubsystem* Inventory = GetInventory();
    return Inventory && IPlantHarvestReceiver::Execute_TryReceiveHarvest(Inventory, Yield);
}

void AAshFarmWarehouse::PrintInventory()
{
    if (const UAshFarmInventorySubsystem* Inventory = GetInventory())
    {
        UE_LOG(LogAshFarmWarehouse, Display, TEXT("Warehouse: %d / %d"), Inventory->GetUsedCapacity(), Inventory->GetCapacity());
        for (const FAshFarmInventoryEntry& Entry : Inventory->GetEntries(NAME_None, true))
        {
            UE_LOG(LogAshFarmWarehouse, Display, TEXT("  %s (%s): %d"),
                *Entry.DisplayName.ToString(), *Entry.ResourceId.ToString(), Entry.Quantity);
        }
    }
}

void AAshFarmWarehouse::ApplyDebugCapacity()
{
    if (UAshFarmInventorySubsystem* Inventory = GetInventory())
    {
        const bool bApplied = Inventory->SetCapacity(DebugCapacity);
        UE_LOG(LogAshFarmWarehouse, Display, TEXT("Warehouse capacity request %d: %s (used %d / %d)"),
            DebugCapacity, bApplied ? TEXT("applied") : TEXT("below current stock"),
            Inventory->GetUsedCapacity(), Inventory->GetCapacity());
    }
}
