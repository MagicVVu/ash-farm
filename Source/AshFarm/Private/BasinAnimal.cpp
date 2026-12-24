#include "BasinAnimal.h"
#include "MonsterBlood.h"
#include "AshFarmAudio.h"
#include "BasinPopulation.h"
#include "CombatSubsystem.h"

#include "Algo/BinarySearch.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FarmDisaster.h"
#include "FarmPlayerController.h"
#include "ExpeditionLoadout.h"
#include "FarmSeason.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace Basin
{
    constexpr float PredatorPitch(bool bFlying) { return bFlying ? 1.21f : .85f; }

    struct FJoint { FName Species; FName Key; FVector Pivot; };
    // The Blender exporter writes the exact same joint origins as the local FBX meshes.
    const FJoint Rig[] = {
#define PART(Kind,Key,X,Y,Z) {TEXT(#Kind), TEXT(#Key), FVector(X,Y,Z)},
#include "FaunaRig.inl"
#include "FrontierRig.inl"
#include "RangeRig.inl"
#undef PART
    };

    FName Parent(FName Species, FName Key, const TMap<FName,FVector>& Joints)
    {
        if (Key == "Body") return NAME_None;
        if (Key == "EarL" || Key == "EarR" || Key == "Jaw" || Key == "Antlers") return "Head";
        // The moth's rear wings hinge on the thorax, independently of its forewings.
        if (Species != "Moth" && Key == "TipL") return "WingL";
        if (Species != "Moth" && Key == "TipR") return "WingR";
        if (Key == "MLL") return "ML";
        if (Key == "MRL") return "MR";
        if (Key == "Head" && Joints.Contains("Neck")) return "Neck";
        if (Key == "FLL") return "FL";
        if (Key == "FRL") return "FR";
        if (Key == "BLL") return "BL";
        if (Key == "BRL") return "BR";
        return "Body";
    }

    bool Ground(UWorld* World, FVector& P)
    {
        FHitResult Hit;
        const FVector Up(0,0,65);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FaunaGround),false);
        if (!World->LineTraceSingleByObjectType(Hit,P+Up,P-Up,
            FCollisionObjectQueryParams(ECC_WorldStatic),Query) || Hit.bStartPenetrating || Hit.ImpactNormal.Z < .71)
            return false;
        P.Z = Hit.ImpactPoint.Z + 1.0;
        return true;
    }

    FString ActionName(FName Key)
    {
        static const TMap<FName,FString> Names = {
            {"Bristle",TEXT("Raising quills")},{"Snap",TEXT("Snapping at insects")},{"Scavenge",TEXT("Scavenging")},
            {"Thermal",TEXT("Riding a thermal")},{"Stoop",TEXT("Swooping")},
            {"Watch",TEXT("Alert")},{"Graze",TEXT("Grazing")},{"Feed",TEXT("Gathering seeds")},
            {"Herd",TEXT("Roaming in a group")},{"Scout",TEXT("Patrolling the den")},{"Trail",TEXT("Tracking a jerboa")},{"Sniff",TEXT("Sniffing")},
            {"Gather",TEXT("Foraging")},{"Cache",TEXT("Caching seeds")},{"Return",TEXT("Returning home")},
            {"Flee",TEXT("Fleeing")},{"Retreat",TEXT("Seeking shelter")},{"Rest",TEXT("Resting")},
            {"Hunker",TEXT("Bracing for sand")},{"Shelter",TEXT("Evading radiation")},{"Cover",TEXT("Sheltering from acid rain")},
            {"Dig",TEXT("Digging for food")},{"Tuck",TEXT("Curling up")},{"Patrol",TEXT("Patrolling")},
            {"Challenge",TEXT("Warning display")},{"Rush",TEXT("Charging")},{"Bellow",TEXT("Roaring")},
            {"Recover",TEXT("Catching breath")},{"Withdraw",TEXT("Retreating to den")},{"Burrow",TEXT("Hunkering down")},
            {"Enraged",TEXT("Agitated patrol")},{"Orbit",TEXT("Air patrol")},{"Resonate",TEXT("Growling")},
            {"Swoop",TEXT("Diving")},{"Soar",TEXT("Climbing")},{"Ascend",TEXT("Entering clouds")},
            {"Formation",TEXT("Flocking")},{"Glide",TEXT("Gliding")},{"Windward",TEXT("Climbing into wind")},
            {"BreakAway",TEXT("Banking away")},{"Lure",TEXT("Basking")},{"Bloom",TEXT("Wings irradiated")},
            {"Fold",TEXT("Skimming ground")},{"Scatter",TEXT("Taking flight")},{"Hover",TEXT("Circling low")},
            {"Follow",TEXT("Following parent")},{"Practice",TEXT("Learning to forage")},{"Guard",TEXT("Watching young")},
            {"Hide",TEXT("Hiding in den")},{"Shield",TEXT("Guarding young")},{"Play",TEXT("Playing near den")},
            {"StayHigh",TEXT("Evading at altitude")},{"Share",TEXT("Sharing food")},{"Escort",TEXT("Escorting young")},
            {"LearnFlight",TEXT("Flight training")},{"Regroup",TEXT("Regrouping")},{"Nursery",TEXT("Guarding nest")}
        };
        return Names.FindRef(Key);
    }
}

ABasinAnimal::ABasinAnimal()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("GroundContact")));
    SetActorEnableCollision(false);
    bFindCameraComponentWhenViewTarget = false;
}

TArray<ABasinAnimal*> ABasinAnimal::Census(UWorld* World)
{
    TArray<ABasinAnimal*> Herd;
    for (TActorIterator<ABasinAnimal> It(World); It; ++It)
        if (!It->IsActorBeingDestroyed() && It->Number > 0) Herd.Add(*It);
    Herd.Sort([](const ABasinAnimal& A,const ABasinAnimal& B) { return A.Number < B.Number; });
    return Herd;
}


void ABasinAnimal::GatherRigPaths(TArray<FSoftObjectPath>& Assets)
{
    Assets.Reserve(UE_ARRAY_COUNT(Basin::Rig)+5);
    auto Add=[&](const FString& Name)
    {
        Assets.Emplace(TEXT("/Game/0_/Fauna/")+Name+TEXT(".")+Name);
    };
    for (const auto& Joint:Basin::Rig)
        Add(TEXT("SM_")+Joint.Species.ToString()+TEXT("_")+Joint.Key.ToString());
    for (const TCHAR* Name:{TEXT("SM_Den"),TEXT("SM_Grass"),TEXT("S_MawWarn"),TEXT("S_MawRoar"),TEXT("S_VeilHum")})
        Add(Name);
}

UStaticMeshComponent* ABasinAnimal::Mesh(const FString& Asset, USceneComponent* Parent, FVector Offset,UStaticMesh* Built)
{
    const FString PathName = TEXT("/Game/0_/Fauna/SM_") + Asset;
    UStaticMesh* Model = Built ? Built : LoadObject<UStaticMesh>(nullptr,*PathName);
    if (!Model) return nullptr;
    auto* Part = NewObject<UStaticMeshComponent>(this);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetStaticMesh(Model);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCollisionResponseToAllChannels(ECR_Ignore);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    if (Parent) Part->SetupAttachment(Parent);
    Part->SetRelativeLocation(Offset);
    Part->RegisterComponent();
    return Part;
}

bool ABasinAnimal::CreateRig(ABasinPopulation& Population)
{
    const bool City=Basin::CitySpecies(Life.Species)!=nullptr;
    if (City) Population.CityJoints(Life.Species,Joints);
    else for (const auto& Joint : Basin::Rig)
        if (Joint.Species == Life.Species) Joints.Add(Joint.Key,Joint.Pivot);
    if (!Joints.Contains("Body")) return false;
    // Resolve parent links without depending on the order of the exported parts.
    while (Parts.Num() != Joints.Num())
    {
        const int32 Before = Parts.Num();
        for (const auto& Joint : Joints)
        {
            if (Parts.Contains(Joint.Key)) continue;
            const FName Parent = Basin::Parent(Life.Species,Joint.Key,Joints);
            if (!Parent.IsNone() && !Parts.Contains(Parent)) continue;
            const auto Name = Life.Species.ToString() + TEXT("_") + Joint.Key.ToString();
            UStaticMesh* Built=City?Population.CityPart(Life.Species,Joint.Key,Joints):nullptr;
            if (City && !Built) return false;
            auto* Component = Mesh(Name,Parent.IsNone() ? GetRootComponent() : Parts[Parent].Get(),
                Joint.Value - Joints.FindRef(Parent),Built);
            if (!Component) return false;
            Parts.Add(Joint.Key,Component);
        }
        if (Before == Parts.Num()) return false;
    }
    Parts["Body"]->SetRelativeScale3D(FVector(SizeFactor));
    if (bYoung) ShapeYoung();
    return true;
}

bool ABasinAnimal::Settle(ABasinPopulation& Population,FName Kind, int32 Id, const TArray<FVector>& Trail, float Start, float Size)
{
    Life.Species = Kind;
    Number = Id;
    if (!Life.Monster()) CombatHealth=100.f;
    InitialSize = SizeFactor = Size;
    Time = .81f * Id;
    Life.Forage = Guide.IsValid() || Kind == "Fox" || Life.Monster() || Life.Flying() ? 0 : 4;
    Life.Rest = Kind == "Fox" ? 5.f : 0.f;
    if (IsLeader() && Kind=="Maw")
    {
        Call=LoadObject<USoundWave>(nullptr,TEXT("/Game/0_/Fauna/S_MawWarn"));
        Roar=LoadObject<USoundWave>(nullptr,TEXT("/Game/0_/Fauna/S_MawRoar"));
    }
    if (IsLeader() && Kind=="Veil") Call=LoadObject<USoundWave>(nullptr,TEXT("/Game/0_/Fauna/S_VeilHum"));
    if (Life.Flying())
    {
        if (Trail.Num()!=2 || !CreateRig(Population)) return false;
        Centre=Trail[0];
        Radii=Trail[1];
        OrbitPhase=Start*UE_TWO_PI;
        if (Guide.IsValid()) PhaseOffset=OrbitPhase-Guide->OrbitPhase;
        WingPhase=Time;
        Fly(0.f,Basin::FSenses{});
        PoseFlight();
        return true;
    }
    // Sample once. In particular, never bind a ground animal to an overhead
    // bridge or billboards, nor generate a NavMesh across the entire basin.
    for (int32 I=1; I<Trail.Num(); ++I)
    {
        const int32 N = FMath::CeilToInt(FVector::Dist2D(Trail[I-1],Trail[I])/20.);
        for (int32 J=I==1 ? 0 : 1; J<=N; ++J)
        {
            FVector P = FMath::Lerp(Trail[I-1],Trail[I],double(J)/N);
            if (!Basin::Ground(GetWorld(),P) || (!Path.IsEmpty() && FMath::Abs(P.Z-Path.Last().Z)>20.))
            {
                UE_LOG(LogTemp,Warning,TEXT("Fauna: bad terrain sample %s"),*P.ToString());
                return false;
            }
            if (!Path.IsEmpty()) Length += FVector::Dist2D(Path.Last(),P);
            Path.Add(P);
            Marks.Add(Length);
        }
    }
    if (Length < 100.f || !CreateRig(Population)) return false;
    if (IsMonster() && IsLeader() && !bYoung && Kind==TEXT("Maw"))
    {
        // The default wildlife actor suppresses every collision query, even on a
        // new component. Enable the leader's visibility box only. Its articulated
        // meshes remain NoCollision, so neither the pawn nor the rover is blocked.
        SetActorEnableCollision(true);
        CombatHitbox=NewObject<UBoxComponent>(this,TEXT("MawCombatHitbox"));
        CombatHitbox->SetupAttachment(GetRootComponent());
        CombatHitbox->SetBoxExtent(FVector(215.f,145.f,165.f));
        CombatHitbox->SetRelativeLocation(FVector(0,0,125.f));
        CombatHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        CombatHitbox->SetCollisionObjectType(ECC_WorldDynamic);
        CombatHitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
        CombatHitbox->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        CombatHitbox->SetGenerateOverlapEvents(false);
        CombatHitbox->SetCanEverAffectNavigation(false);
        CombatHitbox->RegisterComponent();
        bCombatReady=true;
    }
    Distance = Start*Length;
    const FVector Travel = (Path.Last()-Path[0]).GetSafeNormal2D();
    Heading = Facing = Travel.Rotation().Yaw;
    LensYaw = Heading + (Life.Browser() ? -78.f : Kind=="Fox" && !bYoung ? 66.f : -64.f);
    // Look inwards from the cub's own bank, clear of the larger foxes' tails.
    if (Kind=="Fox" && bYoung && Guide.IsValid() && Path[0].Y<Guide->Path[0].Y)
        LensYaw=Heading+66.f;
    SetActorLocationAndRotation(Point(Distance),FRotator(0,Facing,0));
    // Followers share existing foraging sites, burrows and seed stores.
    if (Guide.IsValid()) { Pose(0.f); return true; }
    if (Kind=="Armadillo") HabitatProp("Den",Path[0]-Travel*105,1.22f);
    if (Kind=="Fox" || Kind=="Jerboa") HabitatProp("Den",Path[0]-Travel*(Kind=="Fox"?97:51),Kind=="Fox"?1.35f:.74f);
    if (Life.Forage>0) HabitatProp("Grass",Path.Last()+Travel*(Life.Browser()?111:Kind=="Armadillo"?65:40)*SizeFactor,Life.Browser()?1.55f:.80f);
    if (Kind == "Jerboa")
    {
        FVector Site = Path[0]+Travel.RotateAngleAxis(-95.f,FVector::UpVector)*65;
        if (Basin::Ground(GetWorld(),Site))
        {
            Sprout = Mesh("Grass",nullptr,Site-FVector(0,0,2));
            if (Sprout) Sprout->SetVisibility(false);
        }
    }
    Pose(0.f);
    return true;
}

void ABasinAnimal::HabitatProp(const FString& Asset, FVector Position, float Scale)
{
    if (!Basin::Ground(GetWorld(),Position)) return;
    auto* Prop = Mesh(Asset,nullptr,Position-FVector(0,0,2));
    if (!Prop) return;
    Prop->SetWorldRotation(FRotator(0,Heading,0));
    Prop->SetWorldScale3D(FVector(Scale));
    if (Asset == TEXT("Grass")) WildGrass = Prop;
}

bool ABasinAnimal::ApplyCombatHit(float Damage,AActor* Source,const FHitResult* Contact)
{
    if (!IsMonster() || !IsLeader() || bYoung || bCombatDefeated || !FMath::IsFinite(Damage) || Damage<=0.f) return false;
    CombatHealth=FMath::Max(0.f,CombatHealth-Damage);
    const FVector Center=CombatHitbox ? CombatHitbox->GetComponentLocation() : GetActorLocation();
    UMonsterBlood::Spray(this,Life.Flying()?EBloodTint::Veil:EBloodTint::Maw,Center,
        IsValid(Source) ? Source->GetActorLocation() : Center,1.65f,Contact);
    if (CombatHealth>0.f) return true;
    bCombatDefeated=true;
    UAshFarmAudio::Death(this,EMonsterVoice::Beast,Basin::PredatorPitch(Life.Flying()));
    TActorIterator<ABasinPopulation> Population(GetWorld());
    if (Population) Population->DefeatClan(ClanId);
    return true;
}

bool ABasinAnimal::BlastWildlife(UWorld* World,const FVector& Origin,float Radius,AActor* Source,
    const FCollisionQueryParams* CoverQuery)
{
    if (!World || !FMath::IsFinite(Radius) || Radius<=0.f || Origin.ContainsNaN()) return false;
    const FCollisionQueryParams DefaultQuery(SCENE_QUERY_STAT(WildlifeBlast),false,Source);
    const auto& Query=CoverQuery ? *CoverQuery : DefaultQuery;
    TArray<int32,TInlineAllocator<8>> Losses;
    bool Hurt=false;
    for (ABasinAnimal* Animal:Census(World))
    {
        // Combat hitboxes participate in the normal blast overlap. The remaining
        // rigs have no collision, and their actor pivot can be on the ground.
        if (Animal==Source || Animal->bCombatReady || Animal->bCombatDefeated) continue;
        const auto* Body=Animal->Parts.FindRef("Body").Get();
        const FVector Target=Body ? Body->Bounds.Origin : Animal->GetActorLocation();
        const float Range=FVector::Distance(Origin,Target);
        if (Range>Radius || World->LineTraceTestByChannel(Origin,Target,ECC_Visibility,Query)) continue;
        Hurt=true;
        const float Damage=FMath::Lerp(150.f,35.f,Range/Radius);
        Animal->CombatHealth=FMath::Max(0.f,Animal->CombatHealth-Damage);
        if (Animal->Life.Monster())
            UMonsterBlood::Spray(Animal,Animal->Life.Flying()?EBloodTint::Veil:EBloodTint::Maw,Target,Origin,1.35f);
        if (!Animal->Life.Monster()) Animal->Life.Alarm=4.f;
        if (Animal->CombatHealth<=0.f)
        {
            Animal->bCombatDefeated=true;
            Losses.AddUnique(Animal->ClanId);
        }
    }
    // Resolve families only after every member has had an independent cover test.
    if (!Losses.IsEmpty())
    {
        TActorIterator<ABasinPopulation> Population(World);
        if (Population)
        {
            for (int32 Id:Losses) Population->ResolveBlast(Id);
            Population->LinkResidents();
        }
    }
    return Hurt;
}

FVector ABasinAnimal::Point(float Along) const
{
    const int32 I = FMath::Clamp(Algo::LowerBound(Marks,Along),1,Marks.Num()-1);
    const float Alpha = FMath::Clamp((Along - Marks[I-1]) / (Marks[I] - Marks[I-1]),0.f,1.f);
    return FMath::Lerp(Path[I-1],Path[I],Alpha);
}

void ABasinAnimal::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Season = GetWorld()->GetGameState<AFarmSeason>();
    if (!Season || !Season->Result.IsNone() || (!Life.Flying() && Path.Num()<2) || DeltaSeconds<=0.f) return;
    Basin::FSenses Seen;
    Seen.Minute = Season->Minute;
    Seen.Day = Season->Day;
    Seen.bScoutWindow=(Seen.Minute+ClanId*7)%70<36;
    if (bYoung)
    {
        const float Growth=InitialSize*Basin::YoungScale(Seen.Day);
        if (!FMath::IsNearlyEqual(Growth,SizeFactor))
        {
            SizeFactor=Growth;
            Parts["Body"]->SetRelativeScale3D(FVector(SizeFactor));
        }
    }
    if (auto* Hazard = GetWorld()->GetSubsystem<UFarmDisasterSubsystem>())
        Seen.Hazard = Hazard->GetActiveType();
    auto* PC = Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
    const APawn* Visitor = PC && PC->Exploring() ? PC->GetPawn() : nullptr;
    const bool bRam = Life.Browser();
    SenseClan(Seen,Visitor);
    if (Life.Flying() && Life.Alarm>0.f)
    {
        Seen.bShadow=true;
        Life.Alarm=FMath::Max(0.f,Life.Alarm-DeltaSeconds);
    }
    if (Visitor && Life.Monster() && IsLeader())
    {
        const FVector Place=Visitor->GetActorLocation();
        Seen.VisitorRange=Basin::VisitorDistance(GetActorLocation(),Place,Life.Flying());
        if (!Life.Flying() && Seen.VisitorRange<=2080.f && Life.PhaseLeft<=DeltaSeconds)
        {
            // Commit to the closest point on the sampled trail. Never cut through farm buildings.
            double Best=MAX_dbl;
            for (int32 I=0; I<Path.Num(); ++I)
            {
                const double D=FVector::DistSquared2D(Place,Path[I]);
                if (D<Best) { Best=D; Seen.TargetMark=Marks[I]; }
            }
        }
    }
    // Substep after frame hitches and at 4x speed. A trip cannot complete twice on one arrival.
    const FName Previous=Life.Action;
    float Remaining = DeltaSeconds;
    while (Remaining > 0.f)
    {
        const float Dt = FMath::Min(.05f,Remaining);
        if (Life.Flying()) Fly(Dt,Seen);
        else
        {
            float Speed=0.f;
            if (const auto* Parent=Guide.Get())
                Speed=Life.Follow(Seen,Dt,Distance,Length,Parent->Distance/Parent->Length,
                    Parent->Life.Action,bYoung,Time);
            else if (IsLeader() || (!Life.Monster() && !bYoung))
                Speed=Life.Monster() ? Life.Patrol(Seen,Dt,Distance,Length)
                    : Life.Decide(Seen,Dt,AtRefuge(),Length-Distance < .1f);
            MoveAlong(Dt,Speed);
        }
        Remaining -= Dt;
    }
    if (Life.Monster() && IsLeader() && !bCombatDefeated && PC)
    {
        const bool bJournal=PC->GetViewTarget()==this;
        const bool bBellow=Life.Action=="Bellow";
        // The journal has its own close-up mix. Bellow is the Maw's timed damage cue.
        if (bJournal || bBellow)
        {
            if (Life.Action!=Previous)
            {
                const float Gain=bJournal ? .62f : .78f*FMath::Clamp((3000.f-Seen.VisitorRange)/2150.f,0.f,1.f);
                USoundWave* Cue=bBellow ? Roar.Get() :
                    Life.Action=="Challenge" || Life.Action=="Resonate" ? Call.Get() : nullptr;
                if (Cue && Gain>0.f) UGameplayStatics::PlaySound2D(this,Cue,Gain);
            }
        }
        else
        {
            // Radiation alone can trigger a Veil dive without a player in its patrol radius.
            const bool bDetected=Visitor && (Life.Action=="Challenge" || Life.Action=="Rush" ||
                ((Life.Action=="Resonate" || Life.Action=="Swoop") && Seen.VisitorRange<1750.f));
            UAshFarmAudio::Observe(this,EMonsterVoice::Beast,bDetected,Basin::PredatorPitch(Life.Flying()));
        }
    }
    if (Life.Species==TEXT("Maw") && IsLeader() && Visitor && Life.Action==TEXT("Bellow") && Seen.VisitorRange<235.f && GetWorld()->GetTimeSeconds()>=NextAttackAt)
    {
        if (UExpeditionLoadoutComponent* Loadout=PC->GetExpeditionLoadout())
            Loadout->TakeHit(28.f,this);
        NextAttackAt=GetWorld()->GetTimeSeconds()+1.35f;
    }
    // Keep behaviour, travel, age and sound at full frequency. Only the costly visual
    // joint writes run less often at distance. Observing a family opts out.
    PoseAge+=DeltaSeconds;
    const auto* Camera=PC?PC->PlayerCameraManager.Get():nullptr;
    if (Camera && !Cast<ABasinAnimal>(PC->GetViewTarget()))
    {
        const double D2=FVector::DistSquared(Camera->GetCameraLocation(),GetActorLocation());
        const float Interval=D2>FMath::Square(10600.)?.09f:D2>FMath::Square(4900.)?.04f:0.f;
        if (PoseAge<Interval) return;
    }
    if (WildGrass)
    {
        const float Growth = (bRam ? 1.55f : .80f)*SizeFactor*(.32f+.17f*Life.Forage);
        WildGrass->SetWorldScale3D(FVector(Growth));
    }
    if (Sprout && Life.Cached > 0)
    {
        Sprout->SetVisibility(true);
        Sprout->SetWorldScale3D(FVector(FMath::Min(.85f,.24f*Life.Cached)));
    }
    Pose(PoseAge);
    PoseAge=0.f;
}

void ABasinAnimal::MoveAlong(float Dt, float Speed)
{
    const float Old = Distance;
    const float Ahead = FMath::Clamp(Distance+Speed*Dt,0.f,Length);
    if (FMath::Abs(Ahead-Distance) > KINDA_SMALL_NUMBER)
    {
        const FVector Goal = Point(Ahead);
        const FVector Direction = Goal - GetActorLocation();
        Heading = Direction.Rotation().Yaw;
        Facing = FMath::FixedTurn(Facing,Heading,Dt*(Life.Browser()?170.f:320.f));
        // Turn first. Avoid skating backwards while a startled animal pivots.
        if (FMath::Abs(FMath::FindDeltaAngleDegrees(Facing,Heading)) < 33.f)
        {
            Distance = Ahead;
            const FVector Across = Point(Distance+38.f)-Point(Distance-38.f);
            const float Grade = Across.Rotation().Pitch * FMath::Sign(Speed);
            PitchOnSlope = FMath::FInterpTo(PitchOnSlope,Grade,Dt,12.f);
            SetActorLocation(Goal);
        }
    }
    else if (Life.Action=="Challenge" && FMath::Abs(Life.Quarry-Distance)>28.f)
    {
        const FVector Turn=Point(Life.Quarry)-GetActorLocation();
        Facing=FMath::FixedTurn(Facing,float(Turn.Rotation().Yaw),Dt*190.f);
        PitchOnSlope=FMath::FInterpTo(PitchOnSlope,float(Turn.Rotation().Pitch),Dt,6.f);
    }
    else if (AtRefuge())
    {
        // Face out from the den to watch the clearing after a retreat.
        const FVector Outward=(Point(55.f)-Path[0]);
        Facing=FMath::FixedTurn(Facing,float(Outward.Rotation().Yaw),Dt*147.f);
        const double Dot=FVector::DotProduct(Outward.GetSafeNormal2D(),FRotator(0,Facing,0).Vector());
        PitchOnSlope=FMath::FInterpTo(PitchOnSlope,float(Outward.Rotation().Pitch*Dot),Dt,12.f);
    }
    Time += Dt;
    const auto* City=Basin::CitySpecies(Life.Species);
    const float Stride = (City?City->Stride:Life.Species=="Stag" ? 178.f : Life.Browser() ? 150.f : Life.Species=="Fox" ? 106.f :
        Life.Species=="Maw" ? 195.f : Life.Species=="Armadillo" ? 57.f : 64.f)*SizeFactor;
    Cycle = FMath::Fmod(Cycle + FMath::Abs(Old-Distance)/Stride,1.f);
    Gait = FMath::FInterpTo(Gait,Old==Distance ? 0.f : 1.f,Dt,14.f);
    const bool bLower = Life.Action == "Graze" || Life.Action == "Feed" || Life.Action == "Sniff" ||
        Life.Action=="Dig" || Life.Action=="Practice" || Life.Action=="Share" || Life.Action=="Scavenge" || Life.Action=="Snap";
    Feeding = FMath::FInterpTo(Feeding,bLower ? 1.f : 0.f,Dt,4.5f);
    const bool bDown = Life.Action=="Rest" || Life.Action=="Hunker" || Life.Action=="Shelter"
        || Life.Action=="Cover" || Life.Action=="Tuck" || Life.Action=="Burrow" || Life.Action=="Hide";
    Crouch = FMath::FInterpTo(Crouch,bDown ? 1.f : 0.f,Dt,3.f);
}

void ABasinAnimal::Pose(float DeltaSeconds)
{
    if (Life.Flying()) { PoseFlight(); return; }
    if (Life.Monster() || Life.Species=="Armadillo") { PoseFrontier(DeltaSeconds); return; }
    const bool Ram = Life.Browser();
    const bool Mouse = Life.Species=="Jerboa";
    const auto* City=Basin::CitySpecies(Life.Species);
    const bool Hare=Life.Species=="Hare",Skink=Life.Species=="Skink";
    const float Phase = UE_TWO_PI*Cycle;
    const float Sway = FMath::Sin(Phase);
    const float Breath = FMath::Sin(Time*(Life.Species=="Stag"?2.1f:Ram?2.7f:4.6f));
    // A single ballistic arc per two-footed bound. Feet tuck and extend on the same beat.
    const float Hop = Mouse || Hare ? Gait*4.f*Cycle*(1.f-Cycle) : 0.f;
    SetActorRotation(FRotator(PitchOnSlope,Facing+(Skink?Gait*8.f*Sway:0.f),0));
    const auto Turn = [&](FName Key,float Pitch,float Yaw=0.f,float Roll=0.f)
    {
        if (auto* Part=Parts.Find(Key)) (*Part)->SetRelativeRotation(FRotator(Pitch,Yaw,Roll));
    };
    const float Scan = (1.f-Gait)*(1.f-Feeding)*(1.f-Crouch);
    Turn("Neck",-Feeding*55.f-Crouch*22.f+Breath*1.7f,
        Life.Species=="Stag"?Scan*12.f*FMath::Sin(.73f*Time):0.f);
    Turn("Head",Breath*2.f-Feeding*(Ram?12.f:Mouse?31.f:23.f)-Crouch*14.f
        +Scan*(3.f+3.f*FMath::Sin(Time*1.6f)),Scan*22.f*FMath::Sin(Time*.97f),4.f*Scan*Breath);
    Turn("EarL",3.f*Breath,6.f*Breath,8.f*Breath+Crouch*24.f);
    Turn("EarR",-3.f*Breath,-5.f*Breath,-11.f*FMath::Sin(4.f*Time)-Crouch*24.f);
    Turn("Tail",Mouse ? -6.f*Hop : 5.f*Breath-5.f*Gait,
         (Ram?9.f:18.f)*FMath::Sin(Time*1.7f)+9.f*Gait*Sway);
    if (City)
    {
        const float Dig=Life.Action=="Dig"?FMath::Sin(12.f*Time)*14.f:0.f;
        const float Snap=Life.Action=="Snap"?FMath::Max(0.f,FMath::Sin(18.f*Time)):0.f;
        Turn("Head",Breath*1.8f-Feeding*(Skink?9.f:26.f)-9.f*Snap+Dig,Scan*19.f*FMath::Sin(Time),Breath*3.f);
        if (Skink)
        {
            Turn("Tail",0.f,-27.f*Sway*Gait+5.f*Breath);
            Parts["Head"]->SetRelativeLocation(Joints["Head"]+FVector(4.*Snap,0,0));
        }
        if (Life.Species=="Tortoise")
            Parts["Head"]->SetRelativeLocation(Joints["Head"]-FVector(16.*Crouch,0,2.*Crouch));
        if (Life.Species=="Porcupine")
        {
            Display=FMath::FInterpTo(Display,Life.Action=="Bristle"?1.f:0.f,DeltaSeconds,8.f);
            Turn("Crest",Breath*1.2f-19.f*Display);
        }
    }
    static const FName Upper[]={"FL","FR","BL","BR"};
    static const FName Lower[]={"FLL","FRL","BLL","BRL"};
    float Lowest = MAX_flt;
    for (int32 I=0; I<4; ++I)
    {
        const bool Front=I<2;
        if (Mouse)
        {
            Turn(Upper[I],Front ? Feeding*24.f+Breath*7.f-Hop*15.f : -Hop*23.f);
            continue;
        }
        // Diagonal pairs take turns. Flex the second segment only in the swing phase.
        const float Sign = (Hare?Front:(I==0 || I==3)) ? 1.f : -1.f;
        const float Wave = Sign*Sway;
        const float Swing = FMath::Max(0.f,Sign*FMath::Cos(Phase));
        const float Bend = (Front ? -1.f : 1.f) * (Swing*Gait*32.f+Crouch*16.f);
        const float HipAngle = Gait*Wave*(Ram ? 19.f : 26.f)-.48f*Bend;
        Turn(Upper[I],HipAngle);
        Turn(Lower[I],Bend);
        // Solve the vertical root offset from the four articulated paws. Both ends
        // of the sole matter: the toe may touch down before the heel.
        const FVector Hip = Joints[Upper[I]], Knee = Joints[Lower[I]];
        const FVector NewKnee = Hip + FRotator(HipAngle,0,0).RotateVector(Knee-Hip);
        const float PadX = City ? float(Hip.X) : Ram ? (Front ? 57.f : -54.f) : (Front ? 27.f : -26.f);
        for (float Side : {-1.f,1.f})
        {
            const FVector Sole(PadX+Side*(City?3.5f:Ram?8.f:5.f),Knee.Y,0);
            const FVector Paw=NewKnee+FRotator(HipAngle+Bend,0,0).RotateVector(Sole-Knee);
            Lowest=FMath::Min(Lowest,float(Paw.Z));
        }
    }
    const float Height = Mouse ? Hop*17.f : -Lowest+Hop*14.f;
    Parts["Body"]->SetRelativeLocation(FVector(0,0,SizeFactor*Height));
}

FString ABasinAnimal::SpeciesTitle() const
{
    if (const auto* City=Basin::CitySpecies(Life.Species)) return City->Name;
    static const TMap<FName,FString> Names={
        {"Stag",TEXT("Starhorn Deer")},{"Kite",TEXT("Rustwing Kite")},
        {"Fox",TEXT("Ash Fox")},{"Ram",TEXT("Starridge Sheep")},{"Jerboa",TEXT("Glowtail Jerboa")},
        {"Armadillo",TEXT("Saltback Armadillo")},{"Crane",TEXT("Sailwing Crane")},{"Moth",TEXT("Mirror Moth")},
        {"Maw",TEXT("Riftjaw")},{"Veil",TEXT("Eclipse Wraith")}};
    return Names.FindRef(Life.Species);
}

FString ABasinAnimal::StatusText() const
{
    const auto* Clock = GetWorld()->GetGameState<AFarmSeason>();
    return FString::Printf(TEXT("%02d:%02d    %s    ·    %s"),Clock?Clock->Minute/60:0,Clock?Clock->Minute%60:0,
        *HabitatName,*Basin::ActionName(Life.Action));
}

FString ABasinAnimal::WarningText(const FVector& Visitor) const
{
    const float Range=Basin::VisitorDistance(GetActorLocation(),Visitor,Life.Flying());
    if (!IsLeader() || !Life.Monster() || Range>2450.f) return {};
    const TCHAR* Advice=Life.Flying() ? TEXT("Watch the sky") :
        Life.Action=="Challenge" ? TEXT("Back out of its territory") : TEXT("Keep to the trail edges");
    return FString::Printf(TEXT("%s    %s   %.0f m    /    %s    ·    %s"),*NamePlate(),
        Life.Flying()?TEXT("Ground range"):TEXT("Distance"),Range*.01f,*Basin::ActionName(Life.Action),Advice);
}

FString ABasinAnimal::Account() const
{
    if (const auto* City=Basin::CitySpecies(Life.Species)) return City->Notes;
    if (Life.Species=="Stag") return TEXT("Adults watch the hills while fawns forage. Approach and the whole herd bolts.");
    if (Life.Species=="Kite") return TEXT("Adults soar on thermals and swoop. Chicks practice gliding overhead.");
    if (Life.Browser()) return TEXT("Lambs learn to graze by following adults. A single footstep can scatter the herd.");
    if (Life.Species=="Fox") return TEXT("One adult hunts jerboas near the den while the other guards the kits.");
    if (Life.Monster() && bYoung) return Life.Flying()? TEXT("When the leader dives, the young stay high with an escort."):
        TEXT("At the first warning, guards cover the young as they retreat.");
    if (Life.Species=="Maw") return TEXT("Back away when its jaws open to prevent a charge. Radiation extends its reach.");
    if (Life.Species=="Veil") return TEXT("A low growl overhead signals a dive. Radiation can also trigger one.");
    if (Life.Species=="Armadillo") return TEXT("Digs on salt flats at dawn and dusk. Curls up at footsteps or a nearby Riftjaw.");
    if (Life.Species=="Crane") return TEXT("Adults lead the young on patrol. The flock climbs to avoid Eclipse Wraiths.");
    if (Life.Species=="Moth") return TEXT("Basks near the ground at twilight. Flies up when startled and folds its wings in acid rain.");
    return TEXT("Gathers seeds at night and flees from foxes. Buried seeds can sprout.");
}

bool ABasinAnimal::Record()
{
    if (Journal.Contains(Life.Action)) return false;
    Journal.Add(Life.Action);
    return true;
}

FString ABasinAnimal::Notes() const
{
    const FString Last = Journal.IsEmpty()? TEXT("No sightings") : TEXT("Last seen  ")+Basin::ActionName(Journal.Last());
    const FString Seeds = Life.Species=="Jerboa" ? FString::Printf(TEXT("   /   Seeds cached  %d"),GetFamilyCache()) : FString();
    return FString::Printf(TEXT("Behaviors seen  %d    ·    %s%s"),Journal.Num(),*Last,*Seeds);
}

void ABasinAnimal::BecomeViewTarget(APlayerController* PC)
{
    Super::BecomeViewTarget(PC);
    // Begin on the jaw side, but leave the camera on that bank during a fast turn.
    if (Life.Species=="Maw") LensYaw=Facing+56.f;
    // A local observation lamp lifts the near-side fur against the sunrise.
    // Only the one animal being observed needs the lamp and its contact shadows.
    if (!Fill)
    {
        Fill=NewObject<UPointLightComponent>(this);
        Fill->SetMobility(EComponentMobility::Movable);
        Fill->SetCastShadows(true);
        Fill->SetIntensityUnits(ELightUnits::Candelas);
        Fill->SetLightColor(FLinearColor(.71f,.86f,1.f));
        Fill->SetVolumetricScatteringIntensity(0.f);
        Fill->RegisterComponent();
    }
    Fill->SetVisibility(true);
}

void ABasinAnimal::EndViewTarget(APlayerController* PC)
{
    if (Fill) Fill->SetVisibility(false);
    SetClanView(false);
    bOtherBank=false;
    Super::EndViewTarget(PC);
}

void ABasinAnimal::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    const bool Ram = Life.Browser();
    const bool Fox = Life.Species=="Fox";
    const bool Veil=Life.Species=="Veil", Maw=Life.Species=="Maw", Moth=Life.Species=="Moth";
    const bool Armadillo=Life.Species=="Armadillo", Crane=Life.Species=="Crane";
    float Scale=(Life.Species=="Stag"?1.29f:Life.Species=="Kite"?.74f:Ram?1.f:Fox?.59f:Armadillo?.46f:Maw?2.f:Crane?.89f:Moth?.36f:Veil?4.7f:.32f)*SizeFactor;
    FVector Focus=GetActorLocation()+FVector(0,0,Scale*(Life.Flying()?0:Maw?96:Armadillo?60:Ram?88:83));
    const bool Deer=Life.Species=="Stag";
    const float Azimuth=Life.Flying()?Facing+49.f:LensYaw+(Deer?21.f:0.f);
    const float Height=Veil?(bOtherBank?180.f:-176.f):Moth?390.f:Life.Species=="Kite"?151.f:Crane?168.f:Maw?93.f:Armadillo?106.f:bYoung?130.f:64.f;
    FVector Offset=FRotator(0,Azimuth+(bOtherBank?180.f:0.f),0).Vector()*455.f*Scale+FVector(0,0,Scale*Height);
    if (const auto* City=Basin::CitySpecies(Life.Species))
    {
        Scale=SizeFactor*FMath::Max(City->Radius/170.f,City->HalfHeight/87.f);
        Focus=GetActorLocation()+FVector(0,0,City->Airborne()?0.:City->HalfHeight*SizeFactor);
        Offset=FRotator(0,Azimuth+(bOtherBank?180.f:0.f),0).Vector()*455.f*Scale+
            FVector(0,0,Scale*(City->Airborne()?185.f:bYoung?236.f:118.f));
    }
    // Adult deer take the two outside lanes. A low cross-track lens on a fawn
    // would look straight through the closest adult, which has no collision.
    if (Deer && !bClanView)
    {
        const FVector Axis=Offset.GetSafeNormal2D();
        const bool AcrossHerd=Family.ContainsByPredicate([this,Axis](const TWeakObjectPtr<ABasinAnimal>& Other)
        {
            return Other.IsValid() && Other.Get()!=this && !Other->bYoung &&
                (Other->Path[0]-Path[0]).Dot(Axis)>60.;
        });
        if (AcrossHerd)
        {
            const float Tilt=FMath::DegreesToRadians(bYoung?41.f:23.f);
            Offset=(Axis*FMath::Cos(Tilt)+FVector::UpVector*FMath::Sin(Tilt))*Offset.Size();
        }
    }
    if (bClanView) FrameClan(DeltaTime,Focus,Offset,Scale);
    FVector Eye=Focus+Offset;
    // A fixed bank of the gully keeps a crossing animal in profile during a U-turn.
    // Raise the lens if a rock or windbreak occludes that line of sight.
    FHitResult Hit;
    for (int32 I=0; I<4; ++I)
    {
        if (!GetWorld()->LineTraceSingleByChannel(Hit,Focus,Eye,ECC_Visibility)) break;
        Eye=Focus+Offset.RotateAngleAxis((I%2==0 ? 1.f : -1.f)*(I+1)*46.f,FVector::UpVector)+FVector(0,0,Scale*42.f);
    }
    OutResult.Location=Eye;
    OutResult.Rotation=(Focus-Eye).Rotation();
    OutResult.FOV=60.f;
    OutResult.PostProcessBlendWeight=1.f;
    OutResult.PostProcessSettings.bOverride_MotionBlurAmount=true;
    OutResult.PostProcessSettings.MotionBlurAmount=.08f;
    if (Fill)
    {
        const FVector OffsetLight=(Eye-Focus).GetSafeNormal2D().RotateAngleAxis(-23.f,FVector::UpVector);
        Fill->SetWorldLocation(Focus+(OffsetLight*251.f+FVector(0,0,Veil && !bOtherBank?-177:177))*Scale);
        Fill->SetIntensity((Maw?54.f:32.f)*Scale*Scale);
        Fill->SetAttenuationRadius(512.f*Scale);
        Fill->SetSourceRadius(58.f*Scale);
    }
}
