#include "FarmBuildingSubsystem.h"
#include "FarmGameMode.h"
#include "Farmstead.h"

#include "AshFarmInventorySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "FarmBuilding.h"
#include "GameplayTagContainer.h"
#include "GreenhouseCoverComponent.h"
#include "HandPump.h"
#include "AshFarmWarehouse.h"
#include "PlantBed.h"
#include "EngineUtils.h"

namespace
{
    const FName MaterialsId(TEXT("Materials"));
    const TCHAR* RecipePath = TEXT("/Game/0_/Data/DT_Buildings.DT_Buildings");
}

void UFarmBuildingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    BuildingRecipes = LoadObject<UDataTable>(nullptr, RecipePath);
    if (!BuildingRecipes || BuildingRecipes->GetRowStruct() != FFarmBuildingRecipe::StaticStruct())
    {
        UE_LOG(LogTemp, Error, TEXT("M06 building recipes missing or have an invalid row type: %s"), RecipePath);
        BuildingRecipes = nullptr;
    }
}

const FFarmBuildingRecipe* UFarmBuildingSubsystem::FindRecipe(FName RecipeId) const
{
    return BuildingRecipes && BuildingRecipes->GetRowStruct() == FFarmBuildingRecipe::StaticStruct()
        ? BuildingRecipes->FindRow<FFarmBuildingRecipe>(RecipeId, TEXT("Farm building"), false) : nullptr;
}

UAshFarmInventorySubsystem* UFarmBuildingSubsystem::GetInventory() const
{
    UWorld* World = GetWorld();
    return World && World->IsGameWorld() && World->GetGameInstance()
        ? World->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>() : nullptr;
}

bool UFarmBuildingSubsystem::IsLocationFree(FVector Location, FVector Extent) const
{
    const UWorld* World = GetWorld();
    if (!World || Location.ContainsNaN() || Extent.ContainsNaN() || Extent.GetMin() <= 0.0f)
    {
        return false;
    }
    // Require the whole footprint to sit on the top of the tagged farm floor.
    bool bOnFloor = false;
    FVector BuildingCenter = Location;
    for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("FarmGround"))) continue;
        FVector FloorCenter, FloorHalf;
        It->GetActorBounds(false, FloorCenter, FloorHalf);
        const FVector FloorTop(FloorCenter.X, FloorCenter.Y, FloorCenter.Z + FloorHalf.Z);
        bOnFloor = FMath::Abs(Location.X - FloorCenter.X) + Extent.X < FloorHalf.X
            && FMath::Abs(Location.Y - FloorCenter.Y) + Extent.Y < FloorHalf.Y
            && FMath::Abs(Location.Z - FloorTop.Z) < 150.0f;
        BuildingCenter = FVector(Location.X, Location.Y, FloorTop.Z + Extent.Z);
        break;
    }
    if (!bOnFloor) return false;
    const FBox Candidate(BuildingCenter - Extent, BuildingCenter + Extent);
    const FCollisionShape Shape = FCollisionShape::MakeBox(Extent);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(FarmBuildingPlacement), false);
    for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
    {
        if (It->ActorHasTag(TEXT("FarmGround")))
        {
            Params.AddIgnoredActor(*It);
        }
    }
    TArray<FOverlapResult> Overlaps;
    const bool bHasOverlap = World->OverlapMultiByObjectType(
        Overlaps, BuildingCenter, FQuat::Identity,
        FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Shape, Params);
    if (!bHasOverlap) return true;
    for (const FOverlapResult& Overlap : Overlaps)
    {
        AActor* Actor = Overlap.GetActor();
        UPrimitiveComponent* Component = Overlap.GetComponent();
        if (!IsValid(Actor) || Actor->IsActorBeingDestroyed() || !IsValid(Component)) continue;
        FVector OtherCenter, OtherExtent;
        if (Actor->IsA<AFarmBuilding>() || Actor->IsA<APlantBed>() || Actor->IsA<AHandPump>() || Actor->IsA<AAshFarmWarehouse>())
        {
            Actor->GetActorBounds(false, OtherCenter, OtherExtent);
        }
        else
        {
            const FBoxSphereBounds Bounds = Component->CalcBounds(Component->GetComponentTransform());
            OtherCenter = Bounds.Origin;
            OtherExtent = Bounds.BoxExtent;
        }
        const FBox Other(OtherCenter - OtherExtent, OtherCenter + OtherExtent);
        if (Candidate.Intersect(Other)) return false;
    }
    return true;
}

int32 UFarmBuildingSubsystem::GetBuildCost(FName RecipeId) const
{
    const auto* Recipe = FindRecipe(RecipeId);
    return Recipe ? Recipe->MaterialCost : 0;
}

bool UFarmBuildingSubsystem::CanBuild(FName RecipeId, FVector Location) const
{
    const FFarmBuildingRecipe* Recipe = FindRecipe(RecipeId);
    UAshFarmInventorySubsystem* Inventory = GetInventory();
    const bool bClass = Recipe && Recipe->BuildingClass;
    const bool bTag = Recipe && Recipe->TypeTag.IsValid();
    const bool bCost = Recipe && Recipe->MaterialCost > 0;
    const bool bInventory = Inventory && Recipe && Inventory->GetQuantity(MaterialsId) >= Recipe->MaterialCost;
    const bool bMaterialCategory = Inventory && Inventory->HasCategory(MaterialsId, TEXT("Material"));
    const bool bMesh = Recipe && Recipe->Mesh.LoadSynchronous();
    const bool bFree = Recipe && IsLocationFree(Location, Recipe->CollisionExtent);
    return !bBuildInProgress && bClass && bTag && bCost && bInventory && bMaterialCategory && bMesh && bFree;
}

AFarmBuilding* UFarmBuildingSubsystem::Build(FName RecipeId, FVector Location)
{
    if (!CanBuild(RecipeId, Location)) return nullptr;
    TGuardValue<bool> Guard(bBuildInProgress, true);
    const FFarmBuildingRecipe Recipe = *FindRecipe(RecipeId);
    if (!Recipe.BuildingClass->IsChildOf(AFarmBuilding::StaticClass())) return nullptr;
    UAshFarmInventorySubsystem* Inventory = GetInventory();
    UWorld* World = GetWorld();
    if (!Inventory || !World) return nullptr;
    FVector FloorTop = Location;
    for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("FarmGround"))) continue;
        FVector FloorCenter, FloorHalf;
        It->GetActorBounds(false, FloorCenter, FloorHalf);
        FloorTop.Z = FloorCenter.Z + FloorHalf.Z;
        break;
    }
    const FVector Center(Location.X, Location.Y, FloorTop.Z + Recipe.CollisionExtent.Z);
    AFarmBuilding* NewBuilding = World->SpawnActorDeferred<AFarmBuilding>(Recipe.BuildingClass,
        FTransform(Center), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!NewBuilding) return nullptr;
    if (!Inventory->HasCategory(MaterialsId, TEXT("Material")) || Inventory->GetQuantity(MaterialsId) < Recipe.MaterialCost
        || Inventory->RemoveResource(MaterialsId, Recipe.MaterialCost) != Recipe.MaterialCost)
    {
        NewBuilding->Destroy();
        return nullptr;
    }
    NewBuilding->Configure(Recipe);
    NewBuilding->FinishSpawning(FTransform(Center));
    if (!IsValid(NewBuilding) || NewBuilding->IsActorBeingDestroyed())
    {
        Inventory->AddResource(MaterialsId, Recipe.MaterialCost);
        return nullptr;
    }
    Buildings.Add(NewBuilding);
    if (auto* Mode=World->GetAuthGameMode<AFarmGameMode>()) Mode->Record(0,1,0);
    return NewBuilding;
}

bool UFarmBuildingSubsystem::InstallGreenhouse(APlantBed* Bed)
{
    UAshFarmInventorySubsystem* Inventory = GetInventory();
    if (!IsValid(Bed) || Bed->IsActorBeingDestroyed() || Bed->GetWorld() != GetWorld() || !Bed->IsOperational()
        || Bed->FindComponentByClass<UGreenhouseCoverComponent>() || !Inventory
        || Inventory->GetQuantity(MaterialsId) < GreenhouseCost) return false;

    UGreenhouseCoverComponent* Cover = NewObject<UGreenhouseCoverComponent>(Bed);
    if (!Cover) return false;
    Cover->SetupAttachment(Bed->GetRootComponent());
    Cover->RegisterComponent();
    if (!Cover->IsRegistered())
    {
        Cover->DestroyComponent();
        return false;
    }
    Cover->Activate(true);
    Cover->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
    if (Bed->ActorHasTag("ProductionField") && Cover->GetStaticMesh())
    {
        const auto Bounds=Cover->GetStaticMesh()->GetBoundingBox();
        const auto Size=Bounds.GetSize().ComponentMax(FVector(1));
        const FVector Scale=FVector(2*Farmstead::HalfLength,2*Farmstead::HalfWidth,540)/Size;
        Cover->SetRelativeScale3D(Scale);
        Cover->SetRelativeLocation(-Scale*FVector(Bounds.GetCenter().X,Bounds.GetCenter().Y,Bounds.Min.Z));
    }
    if (Inventory->GetQuantity(MaterialsId) < GreenhouseCost || Inventory->RemoveResource(MaterialsId, GreenhouseCost) != GreenhouseCost)
    {
        Cover->DestroyComponent();
        return false;
    }
    if (auto* Mode=GetWorld()->GetAuthGameMode<AFarmGameMode>()) Mode->Record(0,1,0);
    return true;
}

FVector UFarmBuildingSubsystem::GetPreviewExtent(FName RecipeId) const
{
    if (const FFarmBuildingRecipe* Recipe = FindRecipe(RecipeId))
    {
        return Recipe->CollisionExtent;
    }
    return FVector::ZeroVector;
}

int32 UFarmBuildingSubsystem::GetBuildingCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<AFarmBuilding>& Building : Buildings)
    {
        if (Building.IsValid()) ++Count;
    }
    return Count;
}
