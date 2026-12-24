#if WITH_DEV_AUTOMATION_TESTS

#include "MonsterBlood.h"
#include "CityInfected.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonsterBloodTest, "AshFarm.Combat.MonsterBlood",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMonsterBloodTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* World = Fixture.GetTestWorld();
    auto* FX = World->GetSubsystem<UMonsterBlood>();
    auto* Monster = World->SpawnActor<ACityInfected>();
    if (!FX || !Monster) return false;
    Monster->bRaider = true;
    FRandomStream Random(58);
    FHitResult Hit;
    Hit.ImpactPoint = FVector(48,15,133);
    Hit.ImpactNormal = FVector::ForwardVector;
    // Oblique ray: neither the contact normal nor the actor origin points along it.
    Hit.TraceStart = FVector(448,-285,133);
    Hit.TraceEnd = FVector(-352,315,133);
    const FVector Travel = (Hit.TraceEnd-Hit.TraceStart).GetSafeNormal();
    const FVector Origin(500,0,100);
    TArray<FLinearColor> Colors;
    for (int32 I = 0; I < 4; ++I)
    {
        Monster->Configure(I,Random);
        TestFalse(TEXT("Zero damage rejected"),Monster->ApplySupportHit(0,Origin,&Hit));
        TestEqual(TEXT("No burst on rejection"),FX->Next,I);
        TestTrue(TEXT("Accepted damage"),Monster->ApplySupportHit(1,Origin,&Hit));
        auto* Batch = FX->Bursts[I].Batch.Get();
        if (!Batch) return false;
        for (const auto& Drop:FX->Bursts[I].Drops)
            TestTrue(TEXT("Every drop follows the shot"),FVector::DotProduct(Travel,Drop.Velocity.GetSafeNormal())>.75);
        TestTrue(TEXT("Centered on actual contact"),Batch->GetComponentLocation().Equals(Hit.ImpactPoint));
        TestTrue(TEXT("Visible and cosmetic"),!Batch->bHiddenInGame && Batch->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        auto* Tint = Cast<UMaterialInstanceDynamic>(Batch->GetMaterial(0));
        if (!Tint) return false;
        Colors.AddUnique(Tint->K2_GetVectorParameterValue(TEXT("Color")));
    }
    TestEqual(TEXT("Distinct infected colors"),Colors.Num(),4);
    auto* First = FX->Bursts[0].Batch.Get();
    Monster->Configure(0,Random);
    TestTrue(TEXT("Fatal hit"),Monster->ApplySupportHit(500,Origin));
    TestTrue(TEXT("Ring reuses oldest batch"),FX->Bursts[0].Batch.Get()==First);
    TestTrue(TEXT("Same variant always the same hue"),
        CastChecked<UMaterialInstanceDynamic>(First->GetMaterial(0))->K2_GetVectorParameterValue(TEXT("Color"))==Colors[0]);
    TestFalse(TEXT("Dead targets rejected"),Monster->ApplySupportHit(50,Origin));
    TestEqual(TEXT("No spray from dead body"),FX->Next,1);
    FX->Tick(.1f);
    FTransform Pose;
    First->GetInstanceTransform(0,Pose);
    const auto& Burst = FX->Bursts[0];
    const FVector Expected = Burst.Drops[0].Velocity * Burst.Age + FVector(0,0,World->GetGravityZ()*.5*Burst.Age*Burst.Age);
    TestTrue(TEXT("Droplet follows gravity"),Pose.GetLocation().Equals(Expected,.01));
    FX->Tick(.5f);
    for (const auto& Entry : FX->Bursts)
        TestTrue(TEXT("All batches expire"),!Entry.bActive && Entry.Batch->bHiddenInGame);
    return true;
}
#endif
