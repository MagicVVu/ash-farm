#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif
#include "../FootSurface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshFootSurfaceTest, "AshFarm.Audio.FootSurface",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshFootSurfaceTest::RunTest(const FString& Parameters)
{
    using AshFoot::ESurface;
    TestTrue(TEXT("No component"), AshFoot::Surface(FHitResult()) == ESurface::Hard);
    TestTrue(TEXT("Road paint over asphalt"), AshFoot::Detail::Finish("M_spall_tarmac") == ESurface::Hard);
    TestTrue(TEXT("Sandstone is solid rock"), AshFoot::Detail::Finish("MI_Relic_sandstone") == ESurface::Hard);
    TestTrue(TEXT("Dune sand"), AshFoot::Detail::Finish("M_dune_sand") == ESurface::Dirt);
    TestTrue(TEXT("Basin gravel"), AshFoot::Detail::Finish("MI_Relic_gravel") == ESurface::Dirt);
    TestTrue(TEXT("Basin steel"), AshFoot::Detail::Finish("MI_Relic_steel") == ESurface::Metal);
    TestTrue(TEXT("Tread plate"), AshFoot::Detail::Finish("M_tread") == ESurface::Metal);

    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Soil = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/0_/Farmstead/M_alluvium.M_alluvium"));
    auto* Wood = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/0_/Farmstead/M_wood.M_wood"));
    if (!TestNotNull(TEXT("Floor mesh"), Cube) || !TestNotNull(TEXT("Packed soil"), Soil) ||
        !TestNotNull(TEXT("Residential floor"), Wood)) return false;

    auto* Building = World->SpawnActor<AActor>();
    auto* Floor = NewObject<UStaticMeshComponent>(Building);
    Building->SetRootComponent(Floor);
    Building->Tags.Add("FarmGround");
    Floor->SetStaticMesh(Cube);
    Floor->SetMaterial(0, Soil);
    Floor->SetWorldTransform(FTransform(FQuat::Identity, FVector(-2000,0,-51), FVector(148.4,84.4,1)));
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();
    auto Step = [&](double North, double East, ESurface Expected)
    {
        FHitResult Hit;
        return World->LineTraceSingleByChannel(Hit, FVector(North,East,20), FVector(North,East,-20), ECC_Pawn)
            && AshFoot::Surface(Hit) == Expected;
    };
    TestTrue(TEXT("Concrete spine"), Step(-3350, 0, ESurface::Hard));
    TestTrue(TEXT("Canal footbridge"), Step(-3350, 471, ESurface::Metal));
    TestTrue(TEXT("Cultivated soil"), Step(-3350, 1210, ESurface::Dirt));
    TestTrue(TEXT("Boardwalk"), Step(882, 1500, ESurface::Wood));
    TestTrue(TEXT("South gate sill"), Step(-9129, 0, ESurface::Metal));

    // At the same XY the supporting component must win over the farm layout.
    Building->Tags.Reset();
    Building->Tags.Add("CityStorey");
    Floor->SetMaterial(0, Wood);
    TestTrue(TEXT("Residential floor"), Step(-3350, 0, ESurface::Wood));
    Floor->SetVisibility(false);
    TestTrue(TEXT("Invisible ramp under metal steps"), Step(-3350, 0, ESurface::Metal));

    auto* Warehouse = World->SpawnActor<AActor>();
    auto* Apron = NewObject<USceneComponent>(Warehouse);
    Warehouse->SetRootComponent(Apron);
    Apron->ComponentTags.Add("Apron");
    Apron->SetWorldLocationAndRotation(FVector(400,-800,60), FRotator(0,90,0));
    Apron->RegisterComponent();
    auto* Proxy = NewObject<UBoxComponent>(Warehouse);
    Proxy->SetupAttachment(Apron);
    FHitResult Hit;
    Hit.Component = Proxy;
    Hit.ImpactPoint = Apron->GetComponentTransform().TransformPosition(FVector(600,930,0));
    TestTrue(TEXT("Scale on rotated apron"), AshFoot::Surface(Hit) == ESurface::Metal);
    Hit.ImpactPoint = Apron->GetComponentTransform().TransformPosition(FVector(400,930,0));
    TestTrue(TEXT("Adjacent concrete apron"), AshFoot::Surface(Hit) == ESurface::Hard);

    // The ARK ramp is part of one mixed-material mesh. Its midpoint is defined
    // in ark_wreck.py::_deck, in asset coordinates before the level's 90 degree turn.
    auto* Ark = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/0_/Warehouse/Greyline/Meshes/SM_Ark.SM_Ark"));
    if (!TestNotNull(TEXT("ARK mesh"), Ark)) return false;
#if WITH_EDITOR
    // LoadObject may return before the editor cooks the triangle body. Registering
    // during async compilation defers physics creation past this synchronous test.
    FStaticMeshCompilingManager::Get().FinishCompilation({Ark});
#endif
    auto* Wreck = World->SpawnActor<AActor>();
    auto* Deck = NewObject<UStaticMeshComponent>(Wreck);
    Wreck->SetRootComponent(Deck);
    Deck->SetMobility(EComponentMobility::Static);
    Deck->SetStaticMesh(Ark);
    Deck->SetCollisionProfileName(TEXT("BlockAll"));
    Deck->RegisterComponent();
    if (!TestTrue(TEXT("ARK physics ready"), Deck->IsPhysicsStateCreated())) return false;
    FCollisionQueryParams Query;
    Query.bTraceComplex = true;
    Query.bReturnFaceIndex = true;
    FHitResult Ramp;
    if (!TestTrue(TEXT("ARK deck reachable"), World->LineTraceSingleByChannel(Ramp,
        FVector(-12100,5000,180), FVector(-12100,5000,130), ECC_Pawn, Query))) return false;
    TestTrue(TEXT("ARK ramp selected"), Ramp.GetComponent() == Deck);
    TestTrue(TEXT("Metal tread by triangle"), AshFoot::Surface(Ramp) == ESurface::Metal);
    Ramp.FaceIndex = INDEX_NONE;
    TestTrue(TEXT("Same tread with no sweep face index"), AshFoot::Surface(Ramp) == ESurface::Metal);
    return true;
}
#endif
