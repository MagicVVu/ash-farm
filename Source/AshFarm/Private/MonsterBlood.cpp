#include "MonsterBlood.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

TStatId UMonsterBlood::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UMonsterBlood, STATGROUP_Tickables);
}

bool UMonsterBlood::Prepare(FBurst& Burst)
{
    if (Burst.Batch.IsValid()) return true;
    auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (!Sphere || !Base) return false;
    if (!Host.IsValid())
    {
        FActorSpawnParameters Params;
        Params.ObjectFlags |= RF_Transient;
        Host = GetWorld()->SpawnActor<AActor>(Params);
        if (!Host.IsValid()) return false;
    }
    auto* Mesh = NewObject<UInstancedStaticMeshComponent>(Host.Get(), NAME_None, RF_Transient);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetAbsolute(true,true,true);
    Mesh->SetStaticMesh(Sphere);
    Mesh->SetMaterial(0, UMaterialInstanceDynamic::Create(Base, Mesh));
    Mesh->SetCastShadow(false);
    Mesh->SetAffectDistanceFieldLighting(false);
    Mesh->SetVisibleInRayTracing(false);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetHiddenInGame(true);
    Mesh->RegisterComponent();
    Poses.Init(FTransform::Identity, DropCount);
    Mesh->AddInstances(Poses, false, false, false);
    Burst.Batch = Mesh;
    return true;
}

void UMonsterBlood::Spray(AActor* Victim, EBloodTint Tint, FVector Center, FVector Source,
    float Scale, const FHitResult* Contact)
{
    if (!IsValid(Victim) || Victim->GetNetMode() == NM_DedicatedServer) return;
    auto* FX = Victim->GetWorld()->GetSubsystem<UMonsterBlood>();
    if (!FX) return;
    auto& Burst = FX->Bursts[FX->Next];
    if (!FX->Prepare(Burst)) return;
    FX->Next = (FX->Next + 1) % UE_ARRAY_COUNT(FX->Bursts);
    auto* Mesh = Burst.Batch.Get();
    static const FLinearColor Colors[] = {
        {.86f,.006f,.018f}, // Walker
        {1.f,.21f,.008f},   // Runner
        {.38f,.96f,.016f},  // Spitter
        {.51f,.044f,.92f},  // Brute
        {1.f,.59f,.009f},   // Railbreaker
        {.012f,.78f,.94f},  // Storm Sail
        {.018f,.64f,.14f},  // Spire Viper
        {.96f,.018f,.21f},  // Riftjaw
        {.11f,.18f,.92f},   // Eclipse Wraith
        {.91f,.94f,.08f},   // Lantern Moth
        {1.f,.26f,.77f},    // Prism Jelly
        {.59f,.069f,.012f}, // Ember Bat
        {.45f,.72f,1.f},    // Oracle
        {.016f,.79f,.53f},  // Foundry
        {.82f,.016f,.89f}   // Warden
    };
    static_assert(UE_ARRAY_COUNT(Colors)==int32(EBloodTint::Count));
    CastChecked<UMaterialInstanceDynamic>(Mesh->GetMaterial(0))->SetVectorParameterValue(TEXT("Color"), Colors[int32(Tint)]);
    const FVector Entry = Contact ? FVector(Contact->ImpactPoint) : Center;
    const FVector Travel = Contact ? Contact->TraceEnd - Contact->TraceStart : FVector::ZeroVector;
    const FVector Axis = Travel.GetSafeNormal(UE_SMALL_NUMBER,
        (Entry-Source).GetSafeNormal(UE_SMALL_NUMBER,Victim->GetActorForwardVector()));
    // Trace only the struck shape in reverse to locate the exit. A grazing hit
    // follows the original ray, never the surface normal or the camera vector.
    FVector Point = Entry;
    if (auto* Shape = Contact ? Contact->GetComponent() : nullptr)
    {
        FHitResult Exit;
        const FVector Beyond = Entry + Axis*(2.*Shape->Bounds.SphereRadius+1.);
        if (Shape->LineTraceComponent(Exit,Beyond,Entry-Axis,FCollisionQueryParams::DefaultQueryParam)
            && FVector::DotProduct(Exit.ImpactPoint-Entry,Axis)>0.)
            Point = Exit.ImpactPoint;
    }
    FVector Side, Up;
    Axis.FindBestAxisVectors(Side, Up);
    Mesh->SetWorldLocation(Point);
    const float Phase = FX->Random.FRand() * 2.f * UE_PI;
    for (int32 I = 0; I < DropCount; ++I)
    {
        // A fast core trails fine streaks, with slower beads around its edge.
        const float Angle = Phase + I * 2.399963f + FX->Random.FRandRange(-.32f,.32f);
        const FVector Fan = Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
        auto& Drop = Burst.Drops[I];
        const float Size = FX->Random.FRand();
        const float Speed = FX->Random.FRandRange(610.f,930.f) - Size * 300.f;
        const float Spread = I<5 ? FX->Random.FRandRange(.08f,.24f) : FX->Random.FRandRange(.36f,.78f);
        Drop.Velocity = (Axis + Fan*Spread) * (Speed*Scale);
        Drop.Width = (1.55f + Size * 3.2f) * Scale;
        Drop.Life = FX->Random.FRandRange(.27f,.46f);
    }
    Burst.bActive = true;
    Burst.Age = .025f;
    FX->Advance(Burst, 0.f);
    Mesh->SetHiddenInGame(false);
}

void UMonsterBlood::Tick(float Seconds)
{
    for (auto& Burst : Bursts)
        if (Burst.bActive) Advance(Burst, Seconds);
}

void UMonsterBlood::Advance(FBurst& Burst, float Seconds)
{
    auto* Mesh = Burst.Batch.Get();
    Burst.bActive = false;
    if (!Mesh) return;
    const float Age = Burst.Age += Seconds;
    const FVector Gravity(0.,0.,GetWorld()->GetGravityZ());
    for (int32 I = 0; I < DropCount; ++I)
    {
        const auto& Drop = Burst.Drops[I];
        if (Age >= Drop.Life)
        {
            Poses[I] = FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector);
            continue;
        }
        Burst.bActive = true;
        const FVector Position = Drop.Velocity * Age + Gravity * (.5f * Age * Age);
        const FVector Velocity = Drop.Velocity + Gravity * Age;
        const float Width = Drop.Width * (1.f - FMath::SmoothStep(.48f,1.f,Age / Drop.Life));
        const float Stretch = 1.f + 4.6f * FMath::Max(0.f,1.f - Age / .32f);
        Poses[I] = FTransform(FRotationMatrix::MakeFromZ(Velocity).ToQuat(), Position,
            FVector(Width,Width,Width * Stretch) * .01);
    }
    if (Burst.bActive) Mesh->BatchUpdateInstancesTransforms(0, Poses, false, true, true);
    else Mesh->SetHiddenInGame(true);
}
