#include "NightWatch.h"
#include "CityInfected.h"
#include "FarmPlayerController.h"
#include "FarmGlazing.h"
#include "FarmTerminal.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

namespace WatchArt
{
    static UMaterialInterface* Finish(const TCHAR* Id)
    {
        if (FCString::Strcmp(Id,TEXT("cyan"))==0)
            return LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/0_/Warehouse/Greyline/Materials/M_circuit_cyan.M_circuit_cyan"));
        return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/0_/Farmstead/M_%s.M_%s"),Id,Id));
    }
}

AWatchGun::AWatchGun()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
    Head=CreateDefaultSubobject<USceneComponent>(TEXT("Gimbal"));
    Head->SetupAttachment(GetRootComponent());
    Head->SetRelativeLocation(FVector(0,0,142));
}

void AWatchGun::Assemble(bool Beam,bool Preview)
{
    bGhost=Preview;
    bLaser=Beam;
    auto* Box=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Drum=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Part=[&](USceneComponent* Parent, const TCHAR* Mat,FVector Point,FVector Size,
                  bool Round=false,FRotator Angle=FRotator::ZeroRotator)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(this);
        Piece->SetupAttachment(Parent);
        Piece->SetStaticMesh(Round ? Drum : Box);
        Piece->SetRelativeLocationAndRotation(Point,Angle);
        Piece->SetRelativeScale3D(Size*.01);
        Piece->SetMaterial(0,WatchArt::Finish(Mat));
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetCastShadow(!bGhost);
        Piece->RegisterComponent();
        return Piece;
    };
    auto* Stand=GetRootComponent();
    Part(Stand,TEXT("dark"),{0,0,8},{92,92,16},true);
    Part(Stand,TEXT("steel"),{0,0,18},{78,78,6},true);
    Part(Stand,TEXT("steel"),{0,0,70},{28,28,101},true);
    Part(Stand,TEXT("rubber"),{0,0,93},{35,35,28},true);
    for (double Angle: {45.,135.,225.,315.})
    {
        FRotator Facing(0,Angle,0);
        Part(Stand,TEXT("rust"),Facing.Vector()*25+FVector(0,0,42),{67,12,11},false,FRotator(-58,Angle,0));
        Part(Stand,TEXT("dark"),Facing.Vector()*43+FVector(0,0,10),{29,19,17},false,Facing);
        Part(Stand,TEXT("brass"),Facing.Vector()*43+FVector(0,0,22),{8,8,7},true);
    }
    Part(Stand,TEXT("dark"),{0,0,119},{58,58,18},true);
    Stripe=Part(Stand,TEXT("rust"),{0,0,115},{60,60,5},true);
    Part(Head,TEXT("steel"),{0,0,0},{59,48,30});
    Part(Head,TEXT("dark"),{-5,0,16},{42,36,8});
    Part(Head,TEXT("dark"),{9,0,25},{20,26,10});
    Part(Head,Beam?TEXT("cyan"):TEXT("warm"),{20,0,25},{3,21,5});
    for (double S:{-1.,1.})
    {
        Part(Head,Beam?TEXT("bone"):TEXT("olive"),{-4,S*26,3},{58,11,36});
        Part(Head,TEXT("dark"),{-26,S*19,0},{36,21,32});
        for (int I=0;I<4;++I)
            Part(Head,TEXT("rubber"),{-21.+I*8.,S*32,6},{4,3,14},false,FRotator(-24,0,0));
        const FRotator Barrel(90,0,0);
        Part(Head,TEXT("dark"),{55,S*13,1},{12,12,65},true,Barrel);
        for (int I=0;I<4;++I)
            Part(Head,Beam?TEXT("cyan"):TEXT("steel"),{34.+I*8.,S*13,1},{15,15,4},true,Barrel);
        Part(Head,TEXT("steel"),{83,S*13,1},{16,16,14},true,Barrel);
        Part(Head,Beam?TEXT("cyan"):TEXT("rubber"),{91,S*13,1},{11,11,3},true,Barrel);
        if (Beam) Part(Head,TEXT("slate"),{46,S*22,6},{48,7,23});
    }
    SetIndicator(true);
    if (bGhost) return;
    auto* Body=NewObject<UBoxComponent>(this);
    Body->SetupAttachment(Stand);
    Body->SetRelativeLocation(FVector(0,0,80));
    Body->InitBoxExtent(FVector(39,39,80));
    Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Body->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
    Body->SetGenerateOverlapEvents(false);
    Body->SetCanEverAffectNavigation(false);
    Body->RegisterComponent();
    Ray=Part(Stand,Beam?TEXT("cyan"):TEXT("warm"),{0,0,0},{1,1,1},true);
    Ray->SetAbsolute(true,true,true);
    Ray->SetCastShadow(false);
    Ray->SetHiddenInGame(true);
    // Narrow, shadowless work light. Follow the gimbal only during an engagement.
    Searchlight=NewObject<USpotLightComponent>(this);
    Searchlight->SetupAttachment(Head);
    Searchlight->SetRelativeLocation(FVector(45,0,26));
    Searchlight->SetIntensityUnits(ELightUnits::Candelas);
    Searchlight->SetIntensity(Beam?430.f:290.f);
    Searchlight->SetLightColor(Beam?FLinearColor(.58f,.8f,1.f):FLinearColor(1.f,.72f,.42f));
    Searchlight->SetAttenuationRadius(Beam?3850.f:2600.f);
    Searchlight->SetInnerConeAngle(7.f);
    Searchlight->SetOuterConeAngle(18.f);
    Searchlight->SetCastShadows(false);
    Searchlight->SetVisibility(false);
    Searchlight->RegisterComponent();
    Sound=LoadObject<USoundBase>(nullptr,Beam ? TEXT("/Game/0_/Combat/Arsenal/S_Laser.S_Laser") :
        TEXT("/Game/0_/Combat/Arsenal/S_Rifle.S_Rifle"));
}

void AWatchGun::SetIndicator(bool Ready)
{
    if (Ready==bReady || !Stripe) return;
    bReady=Ready;
    Stripe->SetMaterial(0,WatchArt::Finish(Ready ? TEXT("cyan") : TEXT("oxblood")));
}

void AWatchGun::Track(float Dt,const TArray<TObjectPtr<ACityInfected>>& Horde)
{
    if (!Ray) return;
    if (Glow>0 && (Glow-=Dt)<=0) Ray->SetHiddenInGame(true);
    Delay-=Dt;
    Search-=Dt;
    const FVector P=Head->GetComponentLocation();
    const double Range=bLaser?5400.:3025.;
    FCollisionQueryParams Sight(SCENE_QUERY_STAT(WatchSight),false,this);
    auto Clear=[&](ACityInfected* Enemy,FHitResult* Contact=nullptr)
    {
        if (!IsValid(Enemy) || Enemy->IsDead() || FVector::DistSquared2D(P,Enemy->GetActorLocation())>Range*Range) return false;
        FHitResult Hit;
        FHitResult& Result=Contact?*Contact:Hit;
        return GetWorld()->LineTraceSingleByChannel(Result,P,Enemy->GetActorLocation()+FVector(0,0,103),
            ECC_Visibility,Sight) && Result.GetActor()==Enemy;
    };
    if (Search<=0 || (Target.IsValid() && Target->IsDead()))
    {
        Search=.12f;
        Target.Reset();
        struct FCandidate { ACityInfected* Enemy; double DistanceSq; };
        TArray<FCandidate,TInlineAllocator<160>> Within;
        for (const auto& Ref:Horde)
        {
            auto* Enemy=Ref.Get();
            if (!IsValid(Enemy) || Enemy->IsDead()) continue;
            const double D=FVector::DistSquared2D(P,Enemy->GetActorLocation());
            if (D<=Range*Range) Within.Add(FCandidate{Enemy,D});
        }
        Within.Sort([](const FCandidate& A,const FCandidate& B){return A.DistanceSq<B.DistanceSq;});
        // Bound occlusion tests even if the entire wave is behind a wall.
        const int32 Tests=FMath::Min(Within.Num(),12);
        for (int32 I=0;I<Tests;++I)
        {
            // Sample the back ranks too if the nearest six are all blocked.
            const int32 J=I<6 ? I : 6+(I-6)*(Within.Num()-6)/(Tests-6);
            if (Clear(Within[J].Enemy)) { Target=Within[J].Enemy; break; }
        }
    }
    auto* Victim=Target.Get();
    Searchlight->SetVisibility(Victim && !Victim->IsDead());
    if (!Victim || Victim->IsDead()) return;
    FVector End=Victim->GetActorLocation()+FVector(0,0,103);
    const FVector Dir=(End-P).GetSafeNormal();
    Head->SetWorldRotation(FMath::RInterpConstantTo(Head->GetComponentRotation(),Dir.Rotation(),Dt,265.f));
    FHitResult Contact;
    if (Delay>0 || FVector::DotProduct(Head->GetForwardVector(),Dir)<.996 || !Clear(Victim,&Contact)) return;
    const FVector Start=P+Dir*86+Head->GetRightVector()*(Shots%2?13.:-13.);
    auto* Windows=GetWorld()->GetSubsystem<UFarmWindowSystem>();
    const bool Blocked=Windows && Windows->Intercept(P,End,Contact);
    if (Blocked) End=Contact.ImpactPoint;
    else if (!Victim->ApplySupportHit(bLaser?165.f:52.f,P)) return;
    if (bLaser && !Blocked)
    {
        // A collimated burst punches through up to four ranks, but never
        // through a wall, a vehicle or another non-infected obstruction.
        Sight.AddIgnoredActor(Victim);
        for (int32 I=0;I<3;++I)
        {
            FHitResult Hit;
            GetWorld()->LineTraceSingleByChannel(Hit,P,P+Dir*Range,ECC_Visibility,Sight);
            if (Windows && Windows->Intercept(P,P+Dir*Range,Hit))
            {
                End=Hit.ImpactPoint;
                break;
            }
            auto* Behind=Cast<ACityInfected>(Hit.GetActor());
            if (!Behind || !Behind->ApplySupportHit(130.f,P)) break;
            End=Hit.ImpactPoint;
            Sight.AddIgnoredActor(Behind);
        }
    }
    ++Shots;
    Glow=bLaser?.125f:.063f;
    Delay=bLaser?.44f:.086f;
    Ray->SetWorldLocationAndRotation((Start+End)*.5,FRotationMatrix::MakeFromZ(End-Start).Rotator());
    Ray->SetWorldScale3D(FVector(Glow*.36,Glow*.36,(End-Start).Size()*.01));
    Ray->SetHiddenInGame(false);
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const double Distance=PC && PC->GetPawn() ? FVector::Dist(P,PC->GetPawn()->GetActorLocation()) : MAX_dbl;
    if (Sound && Distance<5500.)
        UGameplayStatics::PlaySoundAtLocation(this,Sound,Start,float(.42*(1.-Distance/5500.)),Shots%2?1.03f:.97f);
}

void AWatchGun::OnFarmInteracted_Implementation(APlayerController* Controller)
{
    auto* PC=Cast<AFarmPlayerController>(Controller);
    auto* Guard=ANightWatch::Find(GetWorld());
    if (!Guard || bGhost || !PC || !PC->GetPawn() || PC->IsDriving() || PC->IsIncapacitated()) return;
    if (FVector::Dist(PC->GetPawn()->GetActorLocation(),GetActorLocation())>530) return;
    auto* UI=PC->Terminal.Get();
    const bool Packed=Guard->Pack(this);
    if (UI) UI->Notify(Packed?TEXT("Defence dismantled  /  Materials recovered"):TEXT("Cannot dismantle this sentry"));
}
