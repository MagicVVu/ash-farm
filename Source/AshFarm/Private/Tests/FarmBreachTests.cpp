#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "CityInfected.h"
#include "FarmDisaster.h"
#include "HandPump.h"
#include "PlantBed.h"
#include "NightWatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmBreachTest, "AshFarm.Survival.WallAndFacilities",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmBreachTest::RunTest(const FString& Parameters)
{
    using Route=ACityInfected::ERoute;
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* W=Fixture.GetTestWorld();
    auto* Ground=W->SpawnActor<AActor>();
    auto* Box=NewObject<UBoxComponent>(Ground);
    Ground->SetRootComponent(Box);
    Box->InitBoxExtent(FVector(3000,3000,10));
    Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Box->SetWorldLocation(FVector(0,0,-10));
    Box->RegisterComponent();
    auto* Watch=W->SpawnActor<ANightWatch>();
    auto* Health=W->GetSubsystem<UFarmDisasterSubsystem>();
    if (!Watch || !Health) return false;
    Watch->Walls.Add(ANightWatch::FWall{{0,0,1.5},{1,0,0},{414,0,1.5},736});
    auto Add=[&](int32 Kind,int32 N)
    {
        auto* E=W->SpawnActor<ACityInfected>(FVector(-20,N*40,1.5),FRotator::ZeroRotator);
        E->bRaider=true;
        E->Configure(Kind,Watch->RaidRandom);
        Watch->Approach(*E,0);
        E->Route=Route::Brace;
        const int32 I=Watch->Horde.Add(E);
        int32& First=Watch->CellHeads.FindOrAdd(FIntPoint(-1,FMath::FloorToInt(N*40/112.f)),INDEX_NONE);
        E->NextInCell=First;
        First=I;
        return E;
    };
    ACityInfected* Lead=Add(0,0);
    Add(0,1);
    Add(0,-1);
    Watch->Traverse(*Lead,.1f);
    TestTrue(TEXT("Three walkers cannot climb"),Lead->Route==Route::Brace);
    auto* Support=Add(0,2);
    for (int32 I=0;I<16;++I) Watch->Traverse(*Lead,.1f);
    TestTrue(TEXT("Four walkers create a climb"),Lead->Route==Route::Climb && Lead->GetActorLocation().Z>300);
    Support->ApplySupportHit(200,FVector::ZeroVector);
    Watch->Traverse(*Lead,.1f);
    TestTrue(TEXT("Support death interrupts ascent"),Lead->Route==Route::Drop);
    for (int32 I=0;I<15 && Lead->Route==Route::Drop;++I) Watch->Traverse(*Lead,.1f);
    TestTrue(TEXT("Interrupted walker lands outside"),Lead->Route==Route::Gate && Lead->GetActorLocation().X<50);
    auto* Runner=Add(1,0);
    for (int32 I=0;I<10;++I) Watch->Traverse(*Runner,.1f);
    TestTrue(TEXT("Runner climbs alone"),Runner->GetActorLocation().Z>340);
    Runner->ApplySupportHit(150,FVector::ZeroVector);
    for (int32 I=0;I<18;++I) Runner->FallFromWall(.1f);
    TestTrue(TEXT("Corpse falls clear"),Runner->IsDead() && Runner->GetActorLocation().Z<=2);
    auto* Pump=W->SpawnActor<AHandPump>(FVector(1540,0,0),FRotator::ZeroRotator);
    auto* Bed=W->SpawnActor<APlantBed>(FVector(0,1440,0),FRotator::ZeroRotator);
    if (!Bed || !Pump) return false;
    for (int32 I=0;I<4;++I)
    {
        auto* E=Add(0,0);
        E->Route=Route::Inside;
        E->Facility=Watch->PickFacility(*E);
        TestTrue(TEXT("Three well slots then overflow to idle bed"),E->Facility.Get()==(I<3?static_cast<AActor*>(Pump):Bed));
    }
    TestTrue(TEXT("Strike reaches the pump"),Health->ApplyRaidDamage(Pump,8));
    TestEqual(TEXT("Pump and hazard health agree"),Pump->GetDurability(),92.f);
    TestTrue(TEXT("Disable the field"),Health->ApplyRaidDamage(Bed,100));
    TestEqual(TEXT("Ruined bed cannot grow"),Bed->FindComponentByClass<UDurabilityComponent>()->GetGrowthMultiplier(),0.f);
    TestFalse(TEXT("No duplicate hits at zero"),Health->ApplyRaidDamage(Bed,2));
    return true;
}
#endif
