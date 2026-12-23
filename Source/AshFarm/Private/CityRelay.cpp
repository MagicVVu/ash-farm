#include "CitySiege.h"
#include "ItemFoley.h"

#include "AshFarmInventorySubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "SiegeArt.h"
#include "Sound/SoundWave.h"

namespace RelayArt
{
    constexpr double Deck=320.;
    void SetCover(UBoxComponent* Box,int32 Floors)
    {
        const double Top=90.+Deck*Floors;
        Box->SetRelativeLocation(FVector(0,0,(Top-18.)*.5));
        Box->SetBoxExtent(FVector(232,310,(Top+18.)*.5));
    }
}

ACityRelay::ACityRelay()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Foundation")));
    Barrier=CreateDefaultSubobject<UBoxComponent>(TEXT("RelayStructure"));
    Barrier->SetupAttachment(GetRootComponent());
    Barrier->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Barrier->SetCollisionResponseToAllChannels(ECR_Block);
    Barrier->SetGenerateOverlapEvents(false);
    Barrier->SetCanEverAffectNavigation(false);
    auto* PanelHit=CreateDefaultSubobject<UBoxComponent>(TEXT("RepairPedestal"));
    PanelHit->SetupAttachment(GetRootComponent());
    PanelHit->InitBoxExtent(FVector(36,65,84));
    PanelHit->SetRelativeLocation(FVector(266,0,84));
    PanelHit->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PanelHit->SetCollisionResponseToAllChannels(ECR_Block);
    PanelHit->SetGenerateOverlapEvents(false);
    PanelHit->SetCanEverAffectNavigation(false);
    Tags.Add(TEXT("CityRelay"));
}

void ACityRelay::Construct(FVector Street,int32 Number)
{
    Road=Street;
    RelayArt::SetCover(Barrier,Floors);
    FRandomStream R(Number*97543);
    TMap<FString,UInstancedStaticMeshComponent*> Batches;
    // Keep individual rest and debris transforms for the same pieces. Only the tier in motion updates.
    auto Add=[&](int32 Tier,const TCHAR* Mat,FVector Pos,FVector Size,
        FRotator Angle=FRotator::ZeroRotator,const TCHAR* Form=TEXT("Cube"))
    {
        const FString Key=FString(Form)+Mat;
        auto& Batch=Batches.FindOrAdd(Key);
        if (!Batch)
        {
            Batch=SiegeArt::Part<UInstancedStaticMeshComponent>(this,GetRootComponent(),SiegeArt::Shape(Form),SiegeArt::Finish(Mat));
            Batch->SetCullDistances(32000,40000);
        }
        const FTransform Built(Angle,Pos,Size/100.);
        const int32 Index=Batch->AddInstance(Built);
        if (Tier<0) return;
        // Settle along the three closed sides. Keep the street and front repair socket clear.
        const int32 Edge=R.RandRange(0,2);
        const double Spread=R.FRandRange(28,92);
        FVector Landing=Edge==0 ? FVector(-232.-Spread,R.FRandRange(-272,272),0)
            : FVector(R.FRandRange(-207,200),(310.+Spread)*(Edge==1?1.:-1.),0);
        const double Length=FMath::Clamp(Size.GetMax()*.35,36.,145.);
        const double Height=R.FRandRange(12,48);
        Landing.Z=Height*.47+R.FRandRange(0,9);
        const FRotator Tilt(R.FRandRange(-14,14),R.FRandRange(-80,80),R.FRandRange(-27,27));
        FTransform Fallen(Tilt,Landing,FVector(Length,FMath::Clamp(Size.Y*.46,14.,71.),Height)/100.);
        Pieces.Add(FFragment{Index,Tier,Batch,Built,Fallen,float(R.FRandRange(0.f,.27f))});
    };
    Add(-1,TEXT("concrete_dark"),{0,0,32},{478,630,104});
    Add(-1,TEXT("steel"),{0,0,85},{498,648,10});
    Add(-1,TEXT("steel"),{263,0,76},{65,131,166});
    Add(-1,TEXT("rubber"),{296,0,112},{9,118,69});
    Add(-1,TEXT("brass"),{276,0,161},{77,143,12});
    Lamp=SiegeArt::Accent(this,GetRootComponent(),TEXT("Cube"),TEXT("circuit_cyan"),{300,0,133},{6,103,5});
    for (int32 Side : {-1,1})
    {
        Add(-1,TEXT("brass"),{240,Side*238.,55},{18,125,18});
        Add(-1,TEXT("rubber"),{268,Side*60.,66},{51,12,126});
    }
    const TCHAR* Trim=Number%2==0?TEXT("oxblood"):TEXT("olive");
    for (int32 N=0; N<3; ++N)
    {
        const double Z=90.+RelayArt::Deck*N;
        Add(N,TEXT("concrete_dark"),{0,0,Z+159},{420,580,314});
        Add(N,TEXT("concrete"),{0,0,Z+307},{481,638,26});
        for (int32 Side : {-1,1})
        {
            const double S=Side;
            Add(N,TEXT("concrete"),{S*217,0,Z+57},{24,604,116});
            Add(N,TEXT("pane"),{S*212,0,Z+199},{19,575,147});
            Add(N,Trim,{S*225,0,Z+280},{20,599,28});
            Add(N,TEXT("steel"),{S*228,0,Z+115},{33,604,11});
            for (int32 Column=-2;Column<=2;++Column)
                Add(N,TEXT("steel"),{S*224,Column*110.,Z+198},{12,10,156});
            Add(N,TEXT("concrete"),{0,S*293,Z+152},{450,25,300});
            Add(N,Trim,{0,S*308,Z+175},{274,9,142});
            for (int32 Row=0;Row<5;++Row)
                Add(N,TEXT("steel"),{0,S*317,Z+126+Row*23},{238,13,9},FRotator(0,0,S*25));
            for (int32 End : {-1,1})
                Add(N,TEXT("steel"),{End*216.,S*290,Z+153},{42,39,311});
            Add(N,TEXT("rust"),{-235,S*214,Z+160},{29,29,320},FRotator::ZeroRotator,TEXT("Cylinder"));
            Add(N,TEXT("brass"),{-235,S*214,Z+240},{37,37,26},FRotator::ZeroRotator,TEXT("Cylinder"));
        }
        Add(N,TEXT("circuit_warm"),{236,-155,Z+277},{5,152,6});
    }
    Add(2,TEXT("steel"),{0,-110,1160},{222,222,215},FRotator::ZeroRotator,TEXT("Cylinder"));
    for (double Height : {1074.,1235.,1265.})
        Add(2,TEXT("brass"),{0,-110,Height},{234,234,11},FRotator::ZeroRotator,TEXT("Cylinder"));
    Add(2,TEXT("steel"),{0,184,1240},{19,19,388});
    for (int32 N=0; N<4; ++N)
        Add(2,TEXT("zinc"),{0,184,1250.+N*46},{19,185.-N*28,12},FRotator(0,11,0));
    Add(2,TEXT("circuit_cyan"),{0,184,1438},{32,32,32},FRotator::ZeroRotator,TEXT("Sphere"));
    auto Label=[&](FVector Pos,float Height)
    {
        auto* Text=NewObject<UTextRenderComponent>(this);
        Text->SetupAttachment(GetRootComponent());
        Text->SetRelativeLocation(Pos);
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetWorldSize(Height);
        Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Text->SetCanEverAffectNavigation(false);
        Text->SetCullDistance(7200.f);
        Text->RegisterComponent();
        return Text;
    };
    Label({241,-144,54},23.f)->SetText(FText::FromString(FString::Printf(TEXT("RELAY %02d"),Number)));
    Panel=Label({302,0,109},13.f);
    UpdatePanel();
}

void ACityRelay::UpdatePanel()
{
    const bool bOnline=Floors==3 && !IsMoving();
    Lamp->SetMaterial(0,SiegeArt::Finish(bOnline?TEXT("circuit_cyan"):TEXT("circuit_amber")));
    Panel->SetText(FText::FromString(IsMoving() ? (bRebuilding ? TEXT("REBUILD") : TEXT("UNSAFE")) :
        Pending>0 ? TEXT("SALVAGE") : bOnline ? TEXT("ONLINE") : FString::Printf(TEXT("MATS %d"),GetRepairCost())));
}

void ACityRelay::Collapse()
{
    if (IsMoving() || !Floors) return;
    Layer=--Floors;
    Motion=0.f;
    bRebuilding=false;
    UpdatePanel();
    UGameplayStatics::PlaySoundAtLocation(this,LoadObject<USoundWave>(nullptr,TEXT("/Game/0_/Combat/Arsenal/S_Rocket.S_Rocket")),
        GetActorLocation(),.59f,.55f);
}

void ACityRelay::Step(float Seconds)
{
    Cooldown=FMath::Max(0.f,Cooldown-Seconds);
    if (!IsMoving()) return;
    Motion=FMath::Min(1.f,Motion+Seconds/(bRebuilding?1.27f:2.1f));
    TSet<UInstancedStaticMeshComponent*> Changed;
    for (const FFragment& Part:Pieces)
    {
        if (Part.Tier!=Layer || !Part.Batch.IsValid()) continue;
        const double T=FMath::Clamp(((bRebuilding ? 1.f-Motion : Motion)-Part.Lag)/(1.f-Part.Lag),0.f,1.f);
        // Acceleration, twisting and splitting are synchronized to actual floor loss.
        const double Travel=T*T;
        FVector Centre=FMath::Lerp(Part.Built.GetLocation(),Part.Fallen.GetLocation(),Travel);
        const double Arc=4.*T*(1.-T);
        Centre.Z+=Arc*(45.+147.*Part.Lag);
        Centre.Y+=Arc*FMath::Sin(Part.Index*3.1)*90.;
        const FQuat Tilt=FQuat::Slerp(Part.Built.GetRotation(),Part.Fallen.GetRotation(),T);
        const FVector Scale=FMath::Lerp(Part.Built.GetScale3D(),Part.Fallen.GetScale3D(),FMath::SmoothStep(.1,1.,T));
        Part.Batch->UpdateInstanceTransform(Part.Index,FTransform(Tilt,Centre,Scale),false,false,true);
        Changed.Add(Part.Batch.Get());
    }
    for (auto* Batch:Changed) Batch->MarkRenderStateDirty();
    if (Motion<1.f) return;
    // A jetpack pilot can land on the open slab during construction.
    // Do not grow a solid floor through them or charge a second time.
    if (bRebuilding)
    {
        const auto* Player=GetWorld()->GetFirstPlayerController();
        if (Player && Player->GetPawn())
        {
            const FVector Local=GetActorTransform().InverseTransformPosition(Player->GetPawn()->GetActorLocation());
            if (FMath::Abs(Local.X)<278. && FMath::Abs(Local.Y)<358.
                && Local.Z<190.+RelayArt::Deck*(Floors+1) && Local.Z>-100.)
            {
                Panel->SetText(FText::FromString(TEXT("STAND CLEAR")));
                return;
            }
        }
    }
    if (bRebuilding) ++Floors;
    RelayArt::SetCover(Barrier,Floors);
    Layer=bRebuilding && Floors<3 ? Floors : INDEX_NONE;
    Motion=0.f;
    UpdatePanel();
}

FString ACityRelay::GetPrompt() const
{
    if (IsMoving()) return bRebuilding ? TEXT("Rebuilding") : TEXT("Falling debris");
    if (Pending>0)
    {
        auto* Game=GetGameInstance();
        auto* Stock=Game?Game->GetSubsystem<UAshFarmInventorySubsystem>():nullptr;
        if (Stock && Stock->GetRoomFor("Materials")>0) return TEXT("Collect materials");
        if (Floors==3) return TEXT("Materials limit");
    }
    if (Attacker.IsValid() && !Attacker->IsDead()) return TEXT("Repel titan");
    if (GetRepairCost()==0) return TEXT("Relay online");
    return FString::Printf(TEXT("Repair / %d materials"),GetRepairCost());
}

void ACityRelay::RecoverMaterials()
{
    if (!Pending || bPaying) return;
    TGuardValue<bool> Guard(bPaying,true);
    if (auto* Game=GetGameInstance())
        if (auto* Stock=Game->GetSubsystem<UAshFarmInventorySubsystem>())
            Pending-=Stock->AddResource(TEXT("Materials"),Pending);
    UpdatePanel();
}

bool ACityRelay::TryRepair(UAshFarmInventorySubsystem* Stock)
{
    const int32 Cost=GetRepairCost();
    if (!Stock || bPaying || IsMoving() || Cost<=0 || Stock->GetQuantity(TEXT("Materials"))<Cost
        || (Attacker.IsValid() && !Attacker->IsDead())) return false;
    TGuardValue<bool> Guard(bPaying,true);
    if (Stock->RemoveResource(TEXT("Materials"),Cost)!=Cost) return false;
    bRebuilding=true;
    Layer=Floors;
    Motion=0.f;
    Cooldown=180.f;
    UpdatePanel();
    return true;
}

void ACityRelay::OnFarmSelected_Implementation(APlayerController*) {}
void ACityRelay::OnFarmDeselected_Implementation(APlayerController*) {}

void ACityRelay::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    auto* PC=Cast<AFarmPlayerController>(Controller);
    if (!PC || !PC->GetPawn() || PC->IsDriving() || PC->IsJetpackActive() || PC->IsIncapacitated() || bPaying) return;
    const FVector Local=GetActorTransform().InverseTransformPosition(PC->GetPawn()->GetActorLocation());
    auto Notify=[PC](FString Text) { if (PC->Terminal) PC->Terminal->Notify(Text); };
    if (FVector::Dist2D(Local,FVector::ZeroVector)>785. || FMath::Abs(Local.Z)>350.)
        return Notify(TEXT("Approach the relay at street level"));
    if (IsMoving()) return Notify(GetPrompt());
    auto* Game=GetGameInstance();
    auto* Stock=Game ? Game->GetSubsystem<UAshFarmInventorySubsystem>() : nullptr;
    if (!Stock) return;
    if (Pending && Stock->GetRoomFor("Materials")>0)
    {
        const int32 Before=Pending;
        RecoverMaterials();
        if (Before>Pending) ItemFoley::Pick(this,"Materials");
        return Notify(FString::Printf(TEXT("Recovered materials +%d   /   %d held at relay"),Before-Pending,Pending));
    }
    if (Attacker.IsValid() && !Attacker->IsDead()) return Notify(TEXT("Defeat the titan before repairs"));
    if (Floors==3) return Notify(Pending>0 ? TEXT("Materials limit   /   Materials held here") : TEXT("Relay online   /   3 of 3 floors"));
    if (FMath::Abs(Local.X)<278. && FMath::Abs(Local.Y)<358.)
        return Notify(TEXT("Step off the foundation before repairs"));
    const int32 Cost=GetRepairCost();
    if (!TryRepair(Stock))
        return Notify(FString::Printf(TEXT("Pack   /   Materials %d of %d required"),Stock->GetQuantity(TEXT("Materials")),Cost));
    ItemFoley::Use(this,"Materials");
    Notify(FString::Printf(TEXT("Rebuilding relay   /   Materials -%d"),Cost));
    RecoverMaterials();
}
