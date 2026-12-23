#include "FarmGate.h"
#include "ItemFoley.h"
#include "AshFarmInventorySubsystem.h"
#include "CityInfected.h"
#include "FarmPlayerController.h"
#include "FarmSeason.h"
#include "FarmTerminal.h"
#include "GreylineRover.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWaveProcedural.h"

namespace FarmGateWorks
{
    // Farmstead::Campus puts the concrete jambs at +/-480 with a half-width of 84.
    constexpr double Width=396., Height=616., Depth=35.;
    constexpr float Travel=2.15f;
    constexpr float Release=12.f;

    static UMaterialInterface* Finish(FName Id)
    {
        const FString Name=Id.ToString();
        return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/0_/Farmstead/M_%s.M_%s"),*Name,*Name));
    }

    // One instance batch per finish and moving assembly. Only the two carriers
    // and the four control boxes participate in traces and vehicle sweeps.
    struct FFabrication
    {
        USceneComponent* Parent;
        UStaticMesh* Cube;
        TMap<FName,UInstancedStaticMeshComponent*> Groups;
        FFabrication(USceneComponent* InParent,UStaticMesh* InCube): Parent(InParent), Cube(InCube) {}

        UInstancedStaticMeshComponent* Batch(FName Id)
        {
            auto*& Group=Groups.FindOrAdd(Id);
            if (!Group)
            {
                Group=NewObject<UInstancedStaticMeshComponent>(Parent->GetOwner());
                Group->SetupAttachment(Parent);
                Group->SetStaticMesh(Cube);
                Group->SetMaterial(0,Finish(Id));
                Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Group->SetGenerateOverlapEvents(false);
                Group->SetCanEverAffectNavigation(false);
                Group->SetCastShadow(Id=="painted" || Id=="dark");
                Group->RegisterComponent();
            }
            return Group;
        }

        void Plate(FName Id,FVector Center,FVector Size,double Roll=0.)
        {
            Batch(Id)->AddInstance(FTransform(FRotator(0,0,Roll),Center,Size*.01));
        }

        UBoxComponent* Body(FVector At,FVector Extents)
        {
            auto* Box=NewObject<UBoxComponent>(Parent->GetOwner());
            Box->SetupAttachment(Parent);
            Box->SetRelativeLocation(At);
            Box->InitBoxExtent(Extents);
            Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Box->SetCanEverAffectNavigation(false);
            Box->SetGenerateOverlapEvents(false);
            Box->RegisterComponent();
            return Box;
        }
    };

    // Mono synthesis: a hydraulic whine, venting air and a resonant latch.
    // Shares sample data, never the consumable audio queue, between both gates.
    static TArray<int16> Synth(bool bBreak)
    {
        constexpr int32 Rate=22050;
        TArray<int16> Samples;
        const float Duration=bBreak?.85f:Travel;
        Samples.Reserve(FMath::CeilToInt(Rate*Duration));
        FRandomStream Random(317);
        float Pressure=0.f;
        for (int32 I=0;I<Rate*Duration;++I)
        {
            const float T=I/float(Rate);
            const float Air=Random.FRandRange(-1.f,1.f);
            Pressure=Pressure*.92f+Air*.08f;
            const float Thud=FMath::Exp(-11.f*T);
            const float Stroke=FMath::Sin(PI*T/Duration);
            const float Knock=FMath::Sin(2.f*PI*73.f*T)+.43f*FMath::Sin(2.f*PI*231.f*T);
            const float Whine=FMath::Sin(2.f*PI*T*(155.f+7.f*T));
            const float V=bBreak ? Thud*(.45f*Air+.33f*Knock)+Pressure*FMath::Exp(-4.f*T)
                : .27f*Thud*Knock+Stroke*(.12f*Whine+.40f*Pressure)+.11f*Air*(1.f-Stroke);
            const float Fade=FMath::Min(1.f,FMath::Min(T,Duration-T)*70.f);
            Samples.Add(int16(FMath::Clamp(V*Fade,-1.f,1.f)*31000.f));
        }
        return Samples;
    }
}

AFarmGate::AFarmGate()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Tracks")));
    Motor=CreateDefaultSubobject<UAudioComponent>(TEXT("Hydraulics"));
    Motor->SetupAttachment(GetRootComponent());
    Motor->SetRelativeLocation(FVector(0,0,227));
    Motor->bAutoActivate=false;
}

AFarmGate* AFarmGate::Install(UWorld* W,bool bNorth)
{
    if (!W) return nullptr;
    auto* Door=W->SpawnActor<AFarmGate>(bNorth?FVector(4930,650,0):FVector(-9110,0,0),FRotator::ZeroRotator);
    if (!Door) return nullptr;
    Door->bNorthGate=bNorth;
    Door->Assemble();
    Door->Pose();
    Door->UpdateSignal();
    return Door;
}

FVector AFarmGate::GetPanelLocation(bool bInside) const
{
    const double X=(bNorthGate?-213.:550.)*(bInside?1.:-1.);
    return GetActorLocation()+FVector(X,403,130);
}

void AFarmGate::Assemble()
{
    using namespace FarmGateWorks;
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    FFabrication Frame(GetRootComponent(),Cube);
    ReadyLight=Finish("pane");
    WarningLight=Finish("warm");
    OffLight=Finish("rubber");
    Indicators=Frame.Batch("pane");
    const double Station=FMath::Abs(GetPanelLocation(true).X-GetActorLocation().X);
    for (double Side:{-1.,1.})
    {
        auto* Carrier=Frame.Body({0,Side*Width*1.5,Height*.5},{Depth,Width*.5,Height*.5});
        Leaves.Add(Carrier);
        FFabrication Leaf(Carrier,Cube);
        Leaf.Plate("dark",{0,0,0},{34,Width,Height-4});
        Leaf.Plate("rubber",{0,-Side*193,0},{45,10,Height-6});
        Leaf.Plate("zinc",{0,0,-290},{52,Width-12,25});
        for (double Face:{-1.,1.})
        {
            // Recessed lamellae, load ribs and chevrons repeat on the interior.
            for (int32 I=0;I<6;++I)
            {
                const double Z=-225.+I*90;
                Leaf.Plate("painted",{Face*19,Side*10,Z},{9,340,86});
                Leaf.Plate("zinc",{Face*25,Side*10,Z+36},{5,329,5});
                for (double Y:{-145.,146.})
                    Leaf.Plate("dark",{Face*26,Y,Z-18},{6,9,9});
            }
            Leaf.Plate("zinc",{Face*24,-Side*173,0},{16,23,Height-12});
            for (double Z:{-254.,0.,254.})
            {
                Leaf.Plate("dark",{Face*28,-Side*169,Z},{10,44,59});
                Leaf.Plate("brass",{Face*34,-Side*169,Z},{3,39,12});
            }
            for (double Z:{-51.,51.})
                Leaf.Plate("zinc",{Face*27,-Side*8,Z},{8,144,31},-Side*FMath::Sign(Z)*43.);
            for (int32 J=0;J<8;++J)
                Leaf.Plate("brass",{Face*27,-132.+J*39,-246},{6,14,39},Side*29.);
            for (double Z:{-159.,159.})
            {
                Leaf.Plate("dark",{Face*27,Side*8,Z},{10,330,21});
                Leaf.Plate("zinc",{Face*33,Side*8,Z},{3,309,9});
                Leaf.Plate("painted",{Face*33,Side*86,Z},{4,145,17});
            }

            // Sight scratches at the central lock, then a torn-back top plate.
            for (int32 J=0;J<5;++J)
            {
                Leaf.Plate("rust",{Face*31,-Side*(120.-J*13.),-179.+J*11.},{4,6,56.-J*6.},Side*(38.-J*3.));
                Leaf.Plate("rust",{Face*31,-Side*(115.-J*13.),60.+J*8.},{4,8,47.-J*4.},-Side*27.);
            }
            Leaf.Plate("steel",{Face*34,-Side*96,-112},{5,105,22},Side*24.);
            Leaf.Plate("steel",{Face*33,-Side*111,202},{5,80,29},-Side*33.);

            const FVector Panel(Face*Station,Side*403,130);
            Frame.Body(Panel-FVector(0,0,47),{24,29,83});
            Frame.Plate("dark",Panel-FVector(0,0,67),{32,31,124});
            Frame.Plate("zinc",Panel-FVector(0,0,120),{47,56,19});
            Frame.Plate("painted",Panel,{42,54,67});
            Frame.Plate("dark",Panel+FVector(Face*21,0,0),{5,46,54});
            Frame.Plate("pane",Panel+FVector(Face*24,0,11),{3,34,11});
            Frame.Plate("brass",Panel+FVector(Face*24,0,-13),{4,13,12});
            Frame.Plate("zinc",Panel+FVector(0,0,35),{55,58,5});
            Frame.Plate("dark",{Face*73,Side*257,610},{45,100,24});
            Frame.Plate("pane",{Face*96,Side*257,610},{10,84,12});
        }
        Scars.Add(Leaf.Batch("rust"));
        Scars.Add(Leaf.Batch("steel"));
    }
    Sparks=Frame.Batch("warm");
    Scraps=Frame.Batch("rust");
    for (int32 I=0;I<16;++I)
    {
        Sparks->AddInstance(FTransform::Identity);
        if (I<8) Scraps->AddInstance(FTransform::Identity);
    }
    Sparks->SetVisibility(false);
    Scraps->SetVisibility(false);
}

// CanPass describes a single infected/pedestrian lane. Vehicles always sweep
// their own hulls against the actual leaves instead of relying on this flag.
bool AFarmGate::CanPass() const
{
    return Aperture*FarmGateWorks::Width>=60.;
}

void AFarmGate::Pose()
{
    using namespace FarmGateWorks;
    const bool Buckled=Integrity<=45.f;
    for (int32 I=0;I<Leaves.Num();++I)
    {
        const double Side=I?1.:-1.;
        const double Dent=Buckled?(1.-Aperture)*(Integrity>0?1.:1.8):0.;
        Leaves[I]->SetRelativeLocationAndRotation(
            FVector((bNorthGate?-1.:1.)*7.*Dent,Side*Width*(.5+Aperture),Height*.5),
            FRotator(0,(bNorthGate?-1.:1.)*Side*2.*Dent,0));
        Scars[I*2]->SetVisibility(Integrity<=70.f);
        Scars[I*2+1]->SetVisibility(Buckled);
    }
}

bool AFarmGate::LaneOccupied() const
{
    // Use object types: infected are query-only, with a visibility hitbox.
    // The box covers the entire sliding path including the bent latch.
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);
    Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    Objects.AddObjectTypesToQuery(ECC_Vehicle);
    TArray<FOverlapResult> Hits;
    GetWorld()->OverlapMultiByObjectType(Hits,GetActorLocation()+FVector(0,0,308),
        FQuat::Identity,Objects,FCollisionShape::MakeBox(FVector(62,396,308)),
        FCollisionQueryParams(SCENE_QUERY_STAT(GateClearance),false,this));
    for (const FOverlapResult& Hit:Hits)
    {
        const auto* A=Hit.GetActor();
        if (Cast<APawn>(A) || Cast<AGreylineRover>(A)) return true;
        if (const auto* Enemy=Cast<ACityInfected>(A); Enemy && !Enemy->IsDead()) return true;
    }
    return false;
}

void AFarmGate::PlayHydraulics(bool bImpact)
{
    using namespace FarmGateWorks;
    Motor->Stop();
    const auto* PC=GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->GetPawn() || FVector::DistSquared(PC->GetPawn()->GetActorLocation(),GetActorLocation())>6400.*6400.) return;
    static const TArray<int16> Hiss=Synth(false);
    static const TArray<int16> Snap=Synth(true);
    const auto& Samples=bImpact?Snap:Hiss;
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(22050);
    Wave->NumChannels=1;
    Wave->Duration=Samples.Num()/22050.f;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    FSoundAttenuationSettings Falloff;
    Falloff.AttenuationShapeExtents=FVector(700,0,0);
    Falloff.FalloffDistance=5300.f;
    Motor->AdjustAttenuation(Falloff);
    Motor->SetSound(Wave);
    Motor->Play();
    MotorTime=Wave->Duration+.08f;
}

void AFarmGate::Drive(bool bOpen)
{
    bOpening=bOpen;
    bBlocked=!bOpen && Aperture>0 && LaneOccupied();
    Hold=bNight && bOpen && Integrity>0 ? FarmGateWorks::Release:0.f;
    if (!bBlocked && (bOpen?Aperture<1:Aperture>0)) PlayHydraulics(Integrity<=0);
    UpdateSignal();
}

void AFarmGate::UpdateSignal()
{
    const bool Moving=bOpening?Aperture<1:Aperture>0;
    UMaterialInterface* Light=Integrity<=0 ? OffLight.Get() :
        Moving ? (FlashTime<.28f ? WarningLight.Get():OffLight.Get()) :
        bOpening ? ReadyLight.Get():WarningLight.Get();
    if (Indicators->GetMaterial(0)!=Light) Indicators->SetMaterial(0,Light);
}

void AFarmGate::ShowImpact(float Age)
{
    const bool Visible=Age>=0 && Age<.84f;
    Sparks->SetVisibility(Visible && Age<.48f);
    Scraps->SetVisibility(Visible);
    if (!Visible) return;
    for (int32 I=0;I<16;++I)
    {
        const double X=(I%2?1.:-1.)*(42.+(93.+(I*137)%223)*Age);
        const double Y=((I*179)%337-167)*Age;
        const double Z=FMath::Max(10.,162.+((I*67)%352-34)*Age-490.*Age*Age);
        const FVector At(X,Y,Z);
        const FRotator Angle=FVector(X,Y,Z-162).Rotation();
        const double Length=FMath::Max(.01,.26-.46*Age);
        if (Age<.48f) Sparks->UpdateInstanceTransform(I,
            FTransform(Angle,At,FVector(Length,.019,.019)),false,I==15,true);
        if (I<8) Scraps->UpdateInstanceTransform(I,
            FTransform(Angle+FRotator(Age*377.,I*83.,Age*176.),At,{.086,.16,.055}),false,I==7,true);
    }
}

void AFarmGate::Strike(float Damage)
{
    if (!FMath::IsFinite(Damage) || Damage<=0 || Integrity<=0 || bRepairing) return;
    const float Previous=Integrity;
    Integrity=FMath::Max(0.f,Integrity-Damage);
    if ((Previous>70 && Integrity<=70) || (Previous>45 && Integrity<=45) || Integrity<=0) Pose();
    if ((Previous>20 && Integrity<=20) || Integrity<=0)
    {
        ImpactTime=0.f;
        ShowImpact(0.f);
        if (Integrity<=0) Drive(true);
        else PlayHydraulics(true);
    }
}

bool AFarmGate::Restore()
{
    if (bRepairing || Integrity>=100) return false;
    auto* Session=GetWorld()->GetGameInstance();
    auto* Depot=Session?Session->GetSubsystem<UAshFarmInventorySubsystem>():nullptr;
    TGuardValue<bool> InTransaction(bRepairing,true);
    if (!Depot || Depot->GetQuantity("Materials")<2 || Depot->RemoveResource("Materials",2)!=2) return false;
    const bool Broken=Integrity<=0;
    Integrity=100;
    ImpactTime=-1.f;
    ShowImpact(ImpactTime);
    Pose();
    if (Broken) Drive(!bNight);
    ItemFoley::Use(this,"Materials");
    return true;
}

FString AFarmGate::GetPrompt() const
{
    const TCHAR* Name=bNorthGate?TEXT("north gate"):TEXT("south gate");
    if (Integrity<=0) return FString::Printf(TEXT("Repair %s  /  2 materials"),Name);
    if (bBlocked) return FString::Printf(TEXT("Reopen %s  /  Lane blocked"),Name);
    if (Hold>0 && Aperture>=1)
        return FString::Printf(TEXT("Close %s  /  Auto in %d s"),Name,FMath::CeilToInt(Hold));
    const TCHAR* Action=bOpening ? TEXT("Close") : bNight ? TEXT("Open for 12 s") : TEXT("Open");
    return FString::Printf(TEXT("%s  /  %s  %d%%"),Action,Name,FMath::CeilToInt(Integrity));
}

void AFarmGate::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    auto* PC=Cast<AFarmPlayerController>(Controller);
    if (!PC || !PC->GetPawn() || PC->IsDriving() || PC->IsIncapacitated() || PC->IsJetpackActive()) return;
    const FVector P=PC->GetPawn()->GetActorLocation()-GetActorLocation();
    const double PanelX=FMath::Abs(GetPanelLocation(true).X-GetActorLocation().X);
    const bool NearPanel=FVector(FMath::Abs(P.X)-PanelX,FMath::Abs(P.Y)-403.,P.Z-130.).SizeSquared()<=480.*480.;
    const bool NearDoor=Aperture<1 && FMath::Abs(P.X)<450 && FMath::Abs(P.Y)<400 && P.Z<520;
    if (!NearPanel && !NearDoor) return;
    if (Integrity<=0)
    {
        const bool Repaired=Restore();
        if (PC->Terminal) PC->Terminal->Notify(Repaired ? TEXT("Gate restored") : TEXT("Repair requires 2 materials"));
        return;
    }
    Drive(!bOpening);
    if (PC->Terminal)
    {
        const TCHAR* Name=bNorthGate?TEXT("North gate"):TEXT("South gate");
        const TCHAR* Event=bBlocked?TEXT("Clear the lane") : !bOpening?TEXT("Closing") :
            bNight?TEXT("Opening for 12 seconds"):TEXT("Opening");
        PC->Terminal->Notify(FString::Printf(TEXT("%s  /  %s"),Name,Event));
    }
}

void AFarmGate::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Season=GetWorld()->GetGameState<AFarmSeason>();
    if (!Season || !Season->Result.IsNone()) return;
    const float Dt=DeltaSeconds/FMath::Max(.01f,UGameplayStatics::GetGlobalTimeDilation(this));
    if (MotorTime>0 && (MotorTime-=Dt)<=0) Motor->Stop();
    if (ImpactTime>=0)
    {
        ImpactTime+=Dt;
        ShowImpact(ImpactTime);
        if (ImpactTime>=.84f) ImpactTime=-1.f;
    }

    const bool NightNow=Season->Minute>=1200 || Season->Minute<360;
    if (bNight!=NightNow)
    {
        bNight=NightNow;
        if (Integrity>0) Drive(!bNight);
    }
    if (Hold>0 && Aperture>=1 && (Hold-=Dt)<=0) Drive(false);
    const float Target=bOpening?1.f:0.f;
    if (Target==Aperture) return;
    FlashTime=FMath::Fmod(FlashTime+Dt,.56f);
    if (!bOpening)
    {
        const bool Occupied=LaneOccupied();
        if (Occupied && !bBlocked) Motor->Stop();
        if (!Occupied && bBlocked) PlayHydraulics(false);
        bBlocked=Occupied;
    }
    if (!bBlocked)
    {
        Aperture=FMath::FInterpConstantTo(Aperture,Target,Dt,Integrity>0?1.f/FarmGateWorks::Travel:1.55f);
        Pose();
    }
    UpdateSignal();
}
