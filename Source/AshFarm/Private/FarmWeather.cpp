#include "FarmWeather.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "UObject/ConstructorHelpers.h"

AFarmWeatherVisuals::AFarmWeatherVisuals()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickInterval=.1f;
    Root=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    Root->SetMobility(EComponentMobility::Movable);
    Snow=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SnowInstances"));
    Snow->SetMobility(EComponentMobility::Movable);
    Snow->SetupAttachment(Root);
    Snow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Snow->SetCastShadow(false);
    Snow->SetReceivesDecals(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Flake(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if(Flake.Succeeded())
    {
        SnowMesh=Flake.Object;
        Snow->SetStaticMesh(SnowMesh);
    }
}

void AFarmWeatherVisuals::BeginPlay()
{
    Super::BeginPlay();
    if(SnowMesh&&SnowMesh->GetStaticMaterials().Num()>0)
    {
        if(UMaterialInterface* Base=SnowMesh->GetMaterial(0))
        {
            UMaterialInstanceDynamic* White=UMaterialInstanceDynamic::Create(Base,this);
            if(White)
            {
                White->SetVectorParameterValue(TEXT("Color"),FLinearColor(.92f,.96f,1.f,1.f));
                White->SetVectorParameterValue(TEXT("BaseColor"),FLinearColor(.92f,.96f,1.f,1.f));
                White->SetScalarParameterValue(TEXT("Roughness"),.9f);
                Snow->SetMaterial(0,White);
            }
        }
    }
    SetPrecipitation(TEXT("Clear"));
}

void AFarmWeatherVisuals::Tick(float DeltaSeconds)
{
    APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if(!IsValid(Pawn))return;
    const FVector Eye=Pawn->GetPawnViewLocation();
    if(FollowTarget.Get()!=Pawn)
    {
        FollowTarget=Pawn;
        if(Rain)Rain->DeactivateSystem();
        if(Current==TEXT("Rain"))PositionRain();
    }
    else if(Current==TEXT("Rain")&&Rain)
        Rain->SetRelativeLocation(FVector(0,0,1700));
    if(Current==TEXT("Snow"))
    {
        SetActorLocation(Eye);
        Accumulator+=DeltaSeconds;
        if(Accumulator<.2f)return;
        Accumulator=0.f;
        if(Snow->GetInstanceCount()<260)
        {
            for(int32 i=0;i<32&&Snow->GetInstanceCount()<260;++i)
            {
                const float A=FMath::FRand()*2*PI,R=FMath::Sqrt(FMath::FRand())*1400.f;
                const FVector Local(FMath::Cos(A)*R,FMath::Sin(A)*R,FMath::FRandRange(300.f,2600.f));
                const float Size=FMath::FRandRange(.035f,.065f);
                Snow->AddInstance(FTransform(FRotator::ZeroRotator,Local,FVector(Size)));
            }
        }
        else
        {
            for(int32 i=0;i<Snow->GetInstanceCount();++i)
            {
                FTransform T;if(!Snow->GetInstanceTransform(i,T,false))continue;
                FVector P=T.GetLocation();P.Z-=FMath::FRandRange(18.f,36.f);
                P.X+=FMath::FRandRange(-12.f,12.f);P.Y+=FMath::FRandRange(-12.f,12.f);
                if(P.Z<0.f)P.Z=FMath::FRandRange(1800.f,2600.f);
                if(P.Size2D()>1700.f){P.X=FMath::FRandRange(-900.f,900.f);P.Y=FMath::FRandRange(-900.f,900.f);}
                T.SetLocation(P);Snow->UpdateInstanceTransform(i,T,false,true,true);
            }
        }
    }
}

void AFarmWeatherVisuals::PositionRain()
{
    UParticleSystem* FX=LoadObject<UParticleSystem>(nullptr,TEXT("/Game/PolygonFarm/FX/FX_Rain.FX_Rain"));
    APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if(!FX||!IsValid(Pawn))return;
    if(Rain)Rain->DeactivateSystem();
    Rain=UGameplayStatics::SpawnEmitterAttached(FX,Pawn->GetRootComponent(),NAME_None,FVector(0,0,1700),FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,false,EPSCPoolMethod::None,true);
    if(Rain)
    {
        Rain->bAutoDestroy=false;
        Rain->SetWorldScale3D(FVector(18.f));
        Rain->SetRelativeLocation(FVector(0,0,1700));
        Rain->ActivateSystem(true);
    }
}

void AFarmWeatherVisuals::SetPrecipitation(FName Weather)
{
    if(Weather!=TEXT("Clear")&&Weather!=TEXT("Rain")&&Weather!=TEXT("Snow"))return;
    if(Current==Weather&&(Weather!=TEXT("Rain")||IsRainActive()))return;
    Current=Weather;Accumulator=0.f;
    if(Rain)Rain->DeactivateSystem();
    Snow->ClearInstances();
    if(Weather==TEXT("Rain"))PositionRain();
}
