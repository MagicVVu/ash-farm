#include "FarmBlastSparks.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

FFarmBlastSparks::FFarmBlastSparks(AActor* Owner)
{
    if (!IsValid(Owner) || Owner->GetNetMode()==NM_DedicatedServer) return;
    auto* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    // The signal lamp is emissive and cooked with instanced mesh support on Quest.
    auto* Glow = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/0_/Farmstead/M_signal.M_signal"));
    if (!Cube || !Glow) return;
    auto* Mesh = NewObject<UInstancedStaticMeshComponent>(Owner, NAME_None, RF_Transient);
    Mesh->ComponentTags.Add(TEXT("ExpeditionFX"));
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetAbsolute(true,true,true);
    Mesh->SetStaticMesh(Cube);
    Mesh->SetMaterial(0,Glow);
    Mesh->SetCastShadow(false);
    Mesh->SetAffectDistanceFieldLighting(false);
    Mesh->SetVisibleInRayTracing(false);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetHiddenInGame(true);
    Mesh->RegisterComponent();
    Transforms.Init(FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector), Trails*Pieces);
    Mesh->AddInstances(Transforms,false,false,false);
    Batch = Mesh;
}

FVector FFarmBlastSparks::FArc::Point(float T) const
{
    // Normalized ballistic flight. End is where a spark would land without cover.
    return End*T + FVector::UpVector*(Lift*T*(1.f-T));
}

void FFarmBlastSparks::Ignite(FVector Origin, float Radius)
{
    auto* Mesh = Batch.Get();
    if (!Mesh) return;
    auto* World = Mesh->GetWorld();
    Lifetime = 0.f;
    Mesh->SetHiddenInGame(true);
    if (!World || Radius<=0.f) return;
    Mesh->SetWorldLocation(Origin);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FarmBlastSparks),false,Mesh->GetOwner());
    const float AngleOffset = Random.FRand()*2.f*UE_PI;
    for (int32 I=0; I<Trails; ++I)
    {
        // A fast skirt reaches the damage boundary. Shorter jets fan up and
        // down for airborne impacts, with a different lifetime on every arc.
        const bool Outer = I<Trails/2;
        const float Angle = AngleOffset + I*2.399963f + Random.FRandRange(-.09f,.09f);
        const float Z = Outer ? Random.FRandRange(.01f,.23f) : Random.FRandRange(-.68f,.98f);
        const float Flat = FMath::Sqrt(1.f-Z*Z);
        auto& Arc = Arcs[I];
        Arc.End = FVector(Flat*FMath::Cos(Angle),Flat*FMath::Sin(Angle),Z)
            * Radius * (Outer ? Random.FRandRange(.91f,1.f) : Random.FRandRange(.27f,.79f));
        Arc.Life = Outer ? Random.FRandRange(.32f,.44f) : Random.FRandRange(.31f,.54f);
        Arc.Lift = -.5f*World->GetGravityZ()*FMath::Square(Arc.Life);
        Arc.Width = Random.FRandRange(1.6f,3.1f);
        Arc.Stop = Arc.Life;
        // Two chords per arc at ignition, shared by the head and trailing
        // fragments. There are no particle sweeps during subsequent frames.
        for (int32 Half=0; Half<2; ++Half)
        {
            FHitResult Hit;
            if (World->LineTraceSingleByChannel(Hit,Origin+Arc.Point(Half*.5f),
                Origin+Arc.Point((Half+1)*.5f),ECC_Visibility,Query))
            {
                Arc.Stop = FMath::Max(0.f,Arc.Life*.5f*(Half+Hit.Time)-.002f);
                break;
            }
        }
        Lifetime = FMath::Max(Lifetime,Arc.Stop+.085f);
    }
    Age = .012f;
    Advance(0.f);
    Mesh->SetHiddenInGame(false);
}

void FFarmBlastSparks::Advance(float Dt)
{
    if (Lifetime<=0.f) return;
    auto* Mesh = Batch.Get();
    if (!Mesh) return;
    Age += FMath::Max(0.f,Dt);
    if (Age>=Lifetime)
    {
        Mesh->SetHiddenInGame(true);
        Lifetime = 0.f;
        return;
    }
    int32 Index = 0;
    for (const FArc& Arc : Arcs)
    {
        // Short glints follow each long streak. Thinning both dimensions
        // simulates cooling without translucent overdraw or material changes.
        for (int32 I=0; I<Pieces; ++I)
        {
            auto& Pose = Transforms[Index++];
            const float Time = Age - I*.042f;
            const float Fade = Time>0.f && Time<Arc.Stop
                ? 1.f-FMath::SmoothStep(.56f,1.f,Time/Arc.Stop) : 0.f;
            if (Fade<.04f)
            {
                Pose = FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector);
                continue;
            }
            const float Size = Fade*(1.f-.32f*I);
            const FVector Tip = Arc.Point(Time/Arc.Life);
            const FVector Tail = Arc.Point(FMath::Max(0.f,Time-.035f*Size)/Arc.Life);
            const FVector Axis = Tip-Tail;
            const double Width = Arc.Width*Size;
            Pose = FTransform(FRotationMatrix::MakeFromX(Axis).ToQuat(), (Tip+Tail)*.5,
                FVector(Axis.Size(),Width,Width)*.01);
        }
    }
    Mesh->BatchUpdateInstancesTransforms(0,Transforms,false,true,true);
}
