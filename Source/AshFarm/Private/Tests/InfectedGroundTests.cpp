#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "../InfectedGround.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInfectedGroundTest,"AshFarm.Infected.GroundTraversal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInfectedGroundTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World=Fixture.GetTestWorld();
    auto* Body=World->SpawnActor<AActor>();
    auto Box=[&](FVector Centre,FVector Size,double Pitch=0.)
    {
        auto* Actor=World->SpawnActor<AActor>();
        auto* Solid=NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Solid);
        Solid->InitBoxExtent(Size*.5);
        Solid->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Solid->SetWorldLocationAndRotation(Centre,FRotator(Pitch,0,0));
        Solid->RegisterComponent();
    };

    FVector To,Wall;
    auto Walk=[&](FVector& Foot,FVector Delta,int32 Repeats,float Scale=1.f)
    {
        for (int32 I=0;I<Repeats;++I)
        {
            if (!InfectedGround::Travel(*Body,Foot,Delta,Scale,To,Wall))
            {
                AddError(FString::Printf(TEXT("Stopped at %s moving by %s"),*Foot.ToString(),*Delta.ToString()));
                return false;
            }
            Foot=To;
        }
        return true;
    };

    // Use an upper floor so no step can silently snap to the road at Z=0.
    const double Base=610.;
    Box({-150,0,Base-6},{300,280,12});
    for (int32 I=0;I<8;++I)
        Box({14.+28.*I,0,Base+18.*(I+1)-9.},{28,280,18});
    Box({374,0,Base+144.-6.},{300,280,12});
    FVector Foot(-75,0,Base+1.5);
    if (!Walk(Foot,{7,0,0},54)) return false;
    TestEqual(TEXT("Eight separate risers"),Foot.Z,Base+145.5,.25);
    if (!Walk(Foot,{-7,0,0},54)) return false;
    TestEqual(TEXT("Descend without floating"),Foot.Z,Base+1.5,.25);
    if (!Walk(Foot,{99,0,0},4,.94f)) return false;
    TestEqual(TEXT("Runner lunge checks intermediate treads"),Foot.Z,Base+145.5,.25);
    TestFalse(TEXT("No step into a void"),InfectedGround::Travel(*Body,Foot,{0,220,0},1.f,To,Wall));

    // Match the two 113 cm StoreyShell ramps, centre wall and return landing.
    const double Rise=185.5, Run=254., Span=FMath::Sqrt(Run*Run+Rise*Rise);
    const double Pitch=FMath::RadiansToDegrees(FMath::Atan2(Rise,Run));
    Box({-240,1000,Base-6},{240,238,12});
    Box({-240,1000,Base+2*Rise-6},{240,238,12});
    Box({193.5,1000,Base+Rise-6},{119,238,12});
    Box({7,1000,Base+Rise},{257,6,2*Rise});
    for (double Side : {-1.,1.})
    {
        const double Mid=Rise*(Side<0.?.5:1.5);
        Box({7,1000+Side*60,Base+Mid-5*Span/Run},{Span,113,10},-Side*Pitch);
        Box({65,1000+Side*119,Base+Rise},{380,6,2*Rise});
    }
    Foot=FVector(-184,940,Base+1.5);
    if (!Walk(Foot,{13,0,0},29) || !Walk(Foot,{0,15,0},8) || !Walk(Foot,{-13,0,0},29)) return false;
    TestEqual(TEXT("Turn and ascend to next storey"),Foot.Z,Base+2*Rise+1.5,.25);
    if (!Walk(Foot,{13,0,0},29) || !Walk(Foot,{0,-15,0},8) || !Walk(Foot,{-13,0,0},29)) return false;
    TestEqual(TEXT("Return to the original floor"),Foot.Z,Base+1.5,.25);

    Box({0,2000,-6},{720,800,12});
    Box({0,2000,155},{8,360,310});
    Foot=FVector(-42,2000,1.5);
    TestFalse(TEXT("Cannot pass through thin wall"),InfectedGround::Travel(*Body,Foot,{96,0,0},1.f,To,Wall));
    TestTrue(TEXT("Contact faces pursuer"),Wall.X<-.9);
    FVector Slide=FVector::ZeroVector;
    const FVector Contact=Wall;
    for (int32 I=0;I<15;++I)
    {
        Slide=InfectedGround::Slide((FVector(42,2000,1.5)-Foot).GetSafeNormal2D(),Contact,1.f,Slide);
        if (!Walk(Foot,Slide*15.,1)) return false;
    }
    TestTrue(TEXT("Keep sliding past the end of a wall"),FMath::Abs(Foot.Y-2000.)>218. && Foot.X<-35.);
    if (!Walk(Foot,{15,0,0},6)) return false;
    TestTrue(TEXT("Reach the other side around the wall"),Foot.X>35.);

    Box({0,2300,14},{92,150,28});
    Foot=FVector(-120,2300,1.5);
    TestTrue(TEXT("Pass a raised threshold"),InfectedGround::Travel(*Body,Foot,{109,0,0},1.f,To,Wall));
    Box({0,2300,197},{150,150,10});
    TestFalse(TEXT("No head clipping under low lintel"),InfectedGround::Travel(*Body,Foot,{109,0,0},1.f,To,Wall));
    return true;
}
#endif
