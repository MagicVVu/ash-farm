#include "CitySiege.h"

#if !UE_BUILD_SHIPPING
#include "AshFarmInventorySubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FarmPlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace CitySiegeProbe
{
    static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("FarmSiege"),TEXT("Use in a fresh Main session: Test, Air or Ground"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* World)
        {
            if (auto* Encounter=ACitySiegeDirector::Find(World))
                Encounter->Probe(Args.IsEmpty()?TEXT("Ground"):Args[0]);
        }));
}

void ACitySiegeDirector::Probe(const FString& Mode)
{
    auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
    auto* Stock=GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    if (!PC || !PC->GetPawn() || !Stock || PC->IsDriving()) return;
    APawn* Player=PC->GetPawn();
    const bool bTest=Mode.Equals(TEXT("Test"),ESearchCase::IgnoreCase);
    const bool bAir=Mode.Equals(TEXT("Air"),ESearchCase::IgnoreCase);
    const FRandomStream Saved=Random;
    Random.Initialize(43010);
    ACityRelay* Site=nullptr;
    ACityTitan* Unit=nullptr;
    const FVector Area[]={ {17200,16600,0},{48000,35700,0},{85600,-42200,0},{110000,31700,0},{173300,15500,0} };
    for (int32 N=0;!Unit && N<75;++N)
    {
        Site=Survey(Area[N/15]);
        if (!Site) continue;
        Unit=Raid(Site,bAir);
        if (!Unit)
        {
            Relays.Remove(Site);
            Site->Destroy();
        }
    }
    Random=Saved;
    if (!Site || !Unit)
    {
        UE_LOG(LogTemp,Error,TEXT("CitySiege TEST FAIL: no clear city plot or rig. Use a fresh game."));
        return;
    }
    if (!bTest)
    {
        NextRaid=120.f;
        for (double Side:{-1.,1.})
        {
            const FVector Destination=Site->Road+Site->GetActorRightVector()*(Side*2270.)+FVector(0,0,106);
            if (!Player->TeleportTo(Destination,FRotator::ZeroRotator)) continue;
            const FRotator Look=(Unit->Anchor+FVector(0,0,bAir?-462.:463.)-Destination).Rotation();
            Player->SetActorRotation(FRotator(0,Look.Yaw,0));
            if (!PC->IsFirstPerson()) PC->FarmFirstPerson();
            if (auto* Boom=Player->FindComponentByClass<USpringArmComponent>()) Boom->SetWorldRotation(Look);
            break;
        }
        return;
    }
    const int32 Initial=Stock->GetQuantity(TEXT("Materials"));
    bool bOK=Unit->GetHealth()==1400 && Site->GetFloors()==3 && !Site->Pieces.IsEmpty();
    const auto& Part=Site->Pieces.Last();
    FTransform Before,Middle,After,Restored;
    Part.Batch->GetInstanceTransform(Part.Index,Before);
    for (int32 I=0;I<101;++I)
    {
        Unit->Step(.1f,PC);
        Site->Step(.1f);
    }
    Part.Batch->GetInstanceTransform(Part.Index,Middle);
    bOK&=Site->IsMoving() && Site->GetFloors()==2 && !Middle.Equals(Before);
    bOK&=!Site->TryRepair(Stock) && Stock->GetQuantity(TEXT("Materials"))==Initial;
    for (int32 I=0;I<158;++I)
    {
        Unit->Step(.1f,PC);
        Site->Step(.1f);
    }
    Part.Batch->GetInstanceTransform(Part.Index,After);
    bOK&=!Site->IsMoving() && Site->GetFloors()==0 && Site->GetRepairCost()==6 && !After.Equals(Middle);
    bOK&=Site->Barrier->GetUnscaledBoxExtent().Z<70 && !Site->TryRepair(Stock);
    bOK&=Unit->ApplyCombatHit(75.f,Player) && Unit->GetHealth()==1325.f;
    const int32 Capacity=Stock->GetCapacity();
    bOK&=Stock->SetCapacity(Stock->GetUsedCapacity());
    bOK&=UGameplayStatics::ApplyDamage(Unit,1800.f,PC,Player,nullptr)>0 && Unit->IsDead();
    bOK&=!Unit->ApplyCombatHit(75.f,Player) && Site->Pending==0 && Stock->GetQuantity(TEXT("Materials"))==Initial+4;
    bOK&=Stock->SetCapacity(Capacity);
    Site->RecoverMaterials();
    Site->RecoverMaterials();
    bOK&=Stock->GetQuantity(TEXT("Materials"))+Site->Pending==Initial+4;
    bOK&=!Site->TryRepair(nullptr);
    const int32 Supply=Stock->GetQuantity(TEXT("Materials"));
    if (Supply>=6)
    {
        const int32 Held=Stock->RemoveResource(TEXT("Materials"),Supply-5);
        bOK&=!Site->TryRepair(Stock) && Stock->GetQuantity(TEXT("Materials"))==5 && !Site->IsMoving();
        bOK&=Stock->AddResource(TEXT("Materials"),Held)==Held;
        bOK&=Site->TryRepair(Stock) && Stock->GetQuantity(TEXT("Materials"))==Supply-6 && !Site->TryRepair(Stock);
        for (int32 I=0;I<50;++I) Site->Step(.1f);
        Part.Batch->GetInstanceTransform(Part.Index,Restored);
        bOK&=!Site->IsMoving() && Site->GetFloors()==3 && Site->GetRepairCost()==0
            && Site->Barrier->GetUnscaledBoxExtent().Z>500 && Restored.Equals(Before,.05);
    }
    else bOK=false;
    const int32 Net=Stock->GetQuantity(TEXT("Materials"))-Initial;
    if (Net>0) Stock->RemoveResource(TEXT("Materials"),Net);
    if (Net<0) Stock->AddResource(TEXT("Materials"),-Net);
    UE_LOG(LogTemp,Display,TEXT("CitySiege TEST %s  pieces=%d strikes=%d restored=%d materials=%d/%d"),
        bOK?TEXT("PASS"):TEXT("FAIL"),Site->Pieces.Num(),Unit->Strikes,Site->GetFloors(),Stock->GetQuantity(TEXT("Materials")),Initial);
    Titans.Remove(Unit);
    Relays.Remove(Site);
    Unit->Destroy();
    Site->Destroy();
}
#endif
