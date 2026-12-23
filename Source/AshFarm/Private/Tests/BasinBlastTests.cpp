#if WITH_DEV_AUTOMATION_TESTS

#include "BasinAnimal.h"
#include "BasinPopulation.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBasinBlastTest,"AshFarm.Fauna.RocketBlast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBasinBlastTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World=Fixture.GetTestWorld();
    auto* Population=World->SpawnActor<ABasinPopulation>();
    auto Add=[&](int32 Id,int32 Clan,FVector Location,ABasinAnimal* Leader=nullptr)
    {
        auto* A=World->SpawnActor<ABasinAnimal>();
        A->SetActorLocation(Location);
        A->Number=Id;
        A->ClanId=Clan;
        A->Length=200.f;
        A->Life.Species=Clan==1000 ? "Fox" : "Maw";
        A->Leader=Leader ? Leader : A;
        A->Guide=Leader;
        if (Leader) A->AddTickPrerequisiteActor(Leader);
        if (!A->IsMonster()) A->CombatHealth=100.f;
        Population->Sites.FindOrAdd(Clan).Residents.Add(A);
        return A;
    };
    auto* Fox=Add(1000,1000,{10,0,0});
    auto* Adult=Add(1001,1000,{160,0,0},Fox);
    auto* Kit=Add(1002,1000,{0,230,0},Fox);
    Kit->bYoung=true;
    auto* Maw=Add(2000,2000,{0,100,0});
    Maw->bCombatReady=true;
    auto* Guard=Add(2001,2000,{0,-460,0},Maw);
    auto* Outside=Add(2002,2000,{0,-461,0},Maw);
    Population->LinkResidents();

    auto* Wall=World->SpawnActor<AActor>();
    auto* Box=NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->InitBoxExtent({10,40,100});
    Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Box->SetWorldLocation({80,0,0});
    Box->RegisterComponent();

    TestFalse(TEXT("No ordinary combat hits on passive animals"),Fox->ApplyCombatHit(100.f,nullptr));
    TestTrue(TEXT("Blast reaches collisionless animals"),ABasinAnimal::BlastWildlife(World,FVector::ZeroVector,460.f,nullptr));
    TestEqual(TEXT("Wall protects the surviving adult"),Adult->GetCombatHealth(),100.f);
    TestEqual(TEXT("Half radius"),Kit->GetCombatHealth(),7.5f);
    TestEqual(TEXT("Combat leader uses overlap only"),Maw->GetCombatHealth(),500.f);
    TestEqual(TEXT("Edge of blast"),Guard->GetCombatHealth(),465.f);
    TestEqual(TEXT("Outside"),Outside->GetCombatHealth(),500.f);
    TestTrue(TEXT("Remaining adult takes over"),Adult->IsLeader() && Adult->GetGuideId()==0);
    TestEqual(TEXT("Young follow new leader"),Kit->GetGuideId(),1001);
    TestEqual(TEXT("Only the fallen resident was retired"),Population->Sites[1000].Residents.Num(),2);
    TestFalse(TEXT("Still no collision"),Adult->GetActorEnableCollision());
    TestTrue(TEXT("Final adult hit"),ABasinAnimal::BlastWildlife(World,{160,0,10},50.f,nullptr));
    TestTrue(TEXT("Young retreat safely"),Population->Sites[1000].Residents.IsEmpty());
    TestFalse(TEXT("No trophy or permanent defeat"),Population->Sites[1000].bCombatDefeated);
    TestFalse(TEXT("Empty range produces no hit"),ABasinAnimal::BlastWildlife(World,{160,0,10},50.f,nullptr));
    return true;
}

#endif
