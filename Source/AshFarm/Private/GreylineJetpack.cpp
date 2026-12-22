#include "GreylineJetpack.h"

#include "CharacterAppearanceComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

AGreylineJetpack::AGreylineJetpack()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;

    auto MakeMesh = [this](FName Name)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetCollisionProfileName(TEXT("NoCollision"));
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        return Part;
    };
    Frame = MakeMesh(TEXT("Frame"));
    SetRootComponent(Frame);
    for (int Side : {-1, 1})
    {
        // Centimetres from the harness pad to the nozzle exit (ArtSource/Jetpack).
        const FVector Exit(-13.5, Side * 13.5, -22.);
        auto* Plume = MakeMesh(Side < 0 ? TEXT("JetL") : TEXT("JetR"));
        Plume->SetupAttachment(Frame);
        Plume->SetRelativeLocation(Exit);
        Plume->SetCastShadow(false);
        Plume->SetVisibility(false);
        Plumes.Add(Plume);

        auto* Light = CreateDefaultSubobject<UPointLightComponent>(Side < 0 ? TEXT("GlowL") : TEXT("GlowR"));
        Light->SetupAttachment(Frame);
        Light->SetRelativeLocation(Exit - FVector(0.,0.,12.));
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetAttenuationRadius(126.f);
        Light->SetSourceRadius(4.f);
        Light->SetLightColor(FLinearColor(.08f,.69f,1.f));
        Light->SetCastShadows(false);
        Light->SetVisibility(false);
        Lights.Add(Light);
    }
}

AGreylineJetpack* AGreylineJetpack::Install(ACharacter* Character)
{
    if (!IsValid(Character)) return nullptr;
    USkeletalMeshComponent* Mesh = Character->GetMesh();
    if (!Mesh || !Mesh->GetSkeletalMeshAsset()) return nullptr;

    // Manny's joint axes are not the actor axes. Resolve the mounting frame in
    // the bind pose so activating mid-stride never bakes that pose into the pack.
    const FName Spine(TEXT("spine_03"));
    const auto& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    const int32 Bone = Skeleton.FindBoneIndex(Spine);
    if (Bone == INDEX_NONE) return nullptr;
    FTransform SpineInActor = FTransform::Identity;
    for (int32 Index = Bone; Index != INDEX_NONE; Index = Skeleton.GetParentIndex(Index))
    {
        SpineInActor *= Skeleton.GetRefBonePose()[Index];
    }
    SpineInActor *= Mesh->GetRelativeTransform();
    const FTransform Harness(FVector(-10., 0., SpineInActor.GetLocation().Z + 12.));

    auto* Body = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/0_/Warehouse/Greyline/Jetpack/SM_Jetpack_Frame.SM_Jetpack_Frame"));
    auto* Jet = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/0_/Warehouse/Greyline/Jetpack/SM_Jetpack_Plume.SM_Jetpack_Plume"));
    if (!Body || !Jet) return nullptr;

    FActorSpawnParameters Params;
    Params.Owner = Character;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pack = Character->GetWorld()->SpawnActor<AGreylineJetpack>(
        Character->GetActorLocation(), Character->GetActorRotation(), Params);
    if (!Pack) return nullptr;
    Pack->Frame->SetStaticMesh(Body);
    for (auto& Plume : Pack->Plumes) Plume->SetStaticMesh(Jet);
    if (!Pack->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Spine))
    {
        Pack->Destroy();
        return nullptr;
    }
    Pack->SetActorRelativeTransform(Harness.GetRelativeTransform(SpineInActor));
    return Pack;
}

void AGreylineJetpack::SetFlying(bool bEnabled, bool bLanded)
{
    if (bFlying == bEnabled) return;
    bFlying = bEnabled;
    if (AActor* Pilot = GetOwner())
    {
        if (auto* Look = Pilot->FindComponentByClass<UCharacterAppearanceComponent>())
            Look->SetFlight(bEnabled, bLanded);
    }
    if (!bFlying)
    {
        Demand = .67f;
        Thrust = 0.f;
    }
    RefreshVisibility();
}

void AGreylineJetpack::SetFirstPerson(bool bEnabled)
{
    if (bFirstPerson == bEnabled) return;
    bFirstPerson = bEnabled;
    RefreshVisibility();
}

void AGreylineJetpack::SetThrust(float Vertical, bool bFast)
{
    const float Speed = GetOwner() ? GetOwner()->GetVelocity().Size2D() * UGameplayStatics::GetGlobalTimeDilation(this) : 0.f;
    Demand = .62f + .38f * FMath::Clamp(Vertical, -1.f, 1.f)
        + .57f * FMath::Clamp(Speed / 9000.f, 0.f, 1.f) + (bFast ? .24f : 0.f);
}

void AGreylineJetpack::RefreshVisibility()
{
    SetActorHiddenInGame(bFirstPerson);
    const bool bBurning = bFlying && !bFirstPerson;
    SetActorTickEnabled(bBurning);
    if (bBurning)
    {
        Thrust = Demand;
        AnimateExhaust(0.f);
    }
    for (auto& Plume : Plumes) Plume->SetVisibility(bBurning);
    for (auto& Light : Lights) Light->SetVisibility(bBurning);
}

void AGreylineJetpack::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    AnimateExhaust(DeltaSeconds / FMath::Max(.01f, UGameplayStatics::GetGlobalTimeDilation(this)));
}

void AGreylineJetpack::AnimateExhaust(float DeltaSeconds)
{
    Thrust = FMath::FInterpTo(Thrust, Demand, DeltaSeconds, 10.f);
    Phase = FMath::Fmod(Phase + DeltaSeconds * 6.4f, 2.f * PI);
    const auto* Look = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterAppearanceComponent>() : nullptr;
    const float Differential = Look ? Look->FlightBank() * .12f : 0.f;
    for (int32 Index = 0; Index < Plumes.Num(); ++Index)
    {
        const float T = Phase + Index * 2.3f;
        const float Pulse = .07f * FMath::Sin(7.f * T) + .04f * FMath::Sin(11.f * T);
        const float Length = Thrust * (1.f + Pulse + (Index ? -Differential : Differential));
        const float Width = .88f + .10f * Thrust - .24f * Pulse;
        Plumes[Index]->SetRelativeScale3D(FVector(Width, Width, Length));
        Lights[Index]->SetIntensity(1.1f * Length);
    }
}
