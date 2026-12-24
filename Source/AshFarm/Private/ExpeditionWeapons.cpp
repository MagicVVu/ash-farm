#include "ExpeditionLoadout.h"
#include "AshFarmFoley.h"

#include "BasinAnimal.h"
#include "CityInfected.h"
#include "CitySiege.h"
#include "TowerSerpent.h"
#include "Components/StaticMeshComponent.h"
#include "EclipseBasin.h"
#include "EclipseFoundry.h"
#include "EclipseOracle.h"
#include "EclipseSentry.h"
#include "MonsterBlood.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FarmPlayerController.h"
#include "FarmBlastSparks.h"
#include "FarmGlazing.h"
#include "FarmVRWeapon.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"

namespace ExpeditionFX
{
    constexpr float MaxFlight = 1.8f;
    constexpr float BlastRadius = 460.f;
    constexpr float BurstDuration = .18f;

    // Cylinders measure 100 cm across and point up in local space.
    void Trail(UStaticMeshComponent* Effect, const FVector& From, const FVector& To, double Width)
    {
        if (!Effect) return;
        const FVector Delta = To - From;
        if (Delta.IsNearlyZero()) return;
        Effect->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Delta).ToQuat(),
            (From + To) * .5, FVector(Width, Width, Delta.Size()) / 100.));
        Effect->SetHiddenInGame(false);
    }
}

void UExpeditionLoadoutComponent::InitEffects()
{
    if (GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    BlastSparks = MakeShared<FFarmBlastSparks>(GetOwner());
    Amber = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/0_/Farmstead/M_signal.M_signal"));
    Cyan = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/0_/Warehouse/Greyline/Materials/M_cyan.M_cyan"));
    auto* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto Make = [this](UStaticMesh* Mesh)
    {
        auto* Part = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
        Part->ComponentTags.Add(TEXT("ExpeditionFX"));
        Part->SetStaticMesh(Mesh);
        Part->SetMaterial(0, Amber);
        Part->SetAbsolute(true, true, true);
        Part->SetCastShadow(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetHiddenInGame(true);
        Part->RegisterComponent();
        return Part;
    };
    Tracer = Make(Cylinder);
    Rocket = Make(Cylinder);
    Burst = Make(Sphere);
}

bool UExpeditionLoadoutComponent::ApplyImpact(AActor* Target, float Damage, const FHitResult* Contact)
{
    auto* Pawn = Cast<APawn>(GetOwner());
    if (!IsValid(Target) || !Pawn || IsDowned() || !FMath::IsFinite(Damage) || Damage<=0.f) return false;
    bool bAccepted = false;
    if (auto* Infected = Cast<ACityInfected>(Target))
        bAccepted = Infected->ApplyCombatHit(Damage, Pawn, Contact);
    else if (auto* Titan = Cast<ACityTitan>(Target))
        bAccepted = Titan->ApplyCombatHit(Damage,Pawn,Contact);
    else if (auto* Viper=Cast<ATowerSerpent>(Target))
        bAccepted=Viper->ApplyCombatHit(Damage,Pawn,Contact);
    else if (auto* Animal = Cast<ABasinAnimal>(Target))
        bAccepted = Animal->ApplyCombatHit(Damage, Pawn, Contact);
    else if (auto* PC = Cast<AFarmPlayerController>(Pawn->GetController()); PC && IsValid(PC->Basin))
    {
        bAccepted = PC->Basin->TryWeaponHit(Target, Pawn);
        if (bAccepted)
        {
            const auto* Sentry = Cast<AEclipseSentry>(Target);
            EBloodTint Tint = EBloodTint::Warden;
            if (Sentry)
            {
                static constexpr EBloodTint Tints[] = { EBloodTint::LanternMoth, EBloodTint::PrismJelly, EBloodTint::EmberBat };
                Tint = Tints[FMath::Clamp(Sentry->GetSpeciesIndex(),0,2)];
            }
            else if (Target->IsA<AEclipseFoundry>()) Tint = EBloodTint::Foundry;
            else if (Target->IsA<AEclipseOracle>()) Tint = EBloodTint::Oracle;
            UMonsterBlood::Spray(Target,Tint,Target->GetActorLocation(),Pawn->GetActorLocation(),Sentry ? 1.3f : 2.6f,Contact);
        }
    }
    if (bAccepted) HitFlash = 1.f;
    return bAccepted;
}

bool UExpeditionLoadoutComponent::Fire(FHitResult* OutHit, bool bRepeat)
{
    if (OutHit) *OutHit = FHitResult();
    auto* Pawn = Cast<APawn>(GetOwner());
    if (!Pawn || !Pawn->GetController() || !CanAct() || IsHolstered() || FireDelay > 0.f || IsReloading()) return false;
    const bool bMelee = Equipped == EFieldWeapon::Knife;
    const bool bBeam = Equipped == EFieldWeapon::Laser;
    const bool bRocket = Equipped == EFieldWeapon::Launcher;
    const bool bPistol = Equipped == EFieldWeapon::DesertEagle;
    if ((bBeam && bOverheated) || (bRocket && FlightTime > 0.f)) return false;
    if (GetCapacity() > 0 && GetMagazine() == 0)
    {
        // Reserve ammunition starts the same reload as the manual input.
        if (GetReserve() > 0 || WeaponAudio.DryClick(bRepeat)) Reload();
        return false;
    }

    const auto* PC = Cast<AFarmPlayerController>(Pawn->GetController());
    const bool bVR = PC && PC->IsFarmVR();
    const FVector Origin = Pawn->GetPawnViewLocation();
    const double Range = bMelee ? 225. : bBeam ? 16000. : bRocket ? 11700. : bPistol ? 8500. : 12000.;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ExpeditionAim), false, Pawn);
    auto* Windows = GetWorld()->GetSubsystem<UFarmWindowSystem>();
    FVector Muzzle = Origin;
    FVector Direction;
    FRotator Aim;
    if (bVR)
    {
        // A missing controller pose must never redirect an attack along the headset view.
        if (!FarmVRWeapon::FirePose(PC, Equipped, Muzzle, Aim) ||
            FVector::DistSquared(Origin, Muzzle) >= Range * Range) return false;
        Direction = Aim.Vector();
    }
    else
    {
        // Desktop camera picks the reticle target.
        FVector Eye;
        Pawn->GetController()->GetPlayerViewPoint(Eye, Aim);
        FHitResult Sight;
        const FVector Forward = Aim.Vector();
        const FVector AimEnd = Eye + Forward * (Range + FVector::Dist(Origin, Eye));
        GetWorld()->LineTraceSingleByChannel(Sight, Eye, AimEnd, ECC_Visibility, Query);
        // Only a physical shot from the weapon can break the selected pane.
        if (Windows) Windows->Intercept(Eye, AimEnd, Sight, true);
        const FVector AimPoint = Sight.bBlockingHit ? Sight.ImpactPoint : AimEnd;
        const double Ahead = FVector::DotProduct(AimPoint - Origin, Forward);
        if (!bMelee)
        {
            const float Zoom = PC ? PC->AimFraction() : 0.f;
            const FVector Mount = bPistol
                ? FMath::Lerp(FVector(58,13,-8),FVector(66,0,-4),Zoom)
                : FMath::Lerp(FVector(66,13,-12),FVector(66,0,-6),Zoom);
            Muzzle += Aim.RotateVector(Mount) * FMath::Clamp(Ahead/100.,0.,1.);
        }
        Direction = Ahead > 0. ? (AimPoint - Muzzle).GetSafeNormal() : Forward;
    }

    // Check from the pawn to the weapon before applying any hit beyond the barrel.
    // A tracked knife can also reach the far side of a wall.
    FHitResult Hit;
    bool bContact = false;
    if (bVR || !bMelee)
    {
        bContact = bRocket
            ? GetWorld()->SweepSingleByChannel(Hit,Origin,Muzzle,FQuat::Identity,ECC_Visibility,
                FCollisionShape::MakeSphere(7.f),Query)
            : GetWorld()->LineTraceSingleByChannel(Hit,Origin,Muzzle,ECC_Visibility,Query);
        // Preserve the close-cover check even for a glass pane between the
        // pawn and barrel. A contact here consumes this shot exactly once.
        if (Windows && Windows->Intercept(Origin, Muzzle, Hit)) bContact = true;
    }
    const bool bBlockedBarrel = bVR && bContact;

    ++ShotSerial;
    WeaponAudio.ResetTrigger();
    const auto& Voice = FWeaponFoley::Bank(Equipped);
    UAshFarmFoley::Play(this, Voice.Fire, Voice.FireGain, 1.f + (ShotSerial % 5 - 2) * .012f);
    if (bRocket)
    {
        --Rockets;
        FireDelay = .55f;
        FlightTime = ExpeditionFX::MaxFlight;
        RocketLocation = Muzzle;
        RocketVelocity = Direction * 6500.;
        if (bContact) Detonate(Hit.Location,Hit.GetActor());
        return true;
    }

    const FVector End = Muzzle + Direction * (Range - FVector::Dist(Origin,Muzzle));
    if (!bContact)
    {
        bContact = GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, End, ECC_Visibility, Query);
        if (Windows && Windows->Intercept(Muzzle, End, Hit)) bContact = true;
    }
    if (bMelee)
    {
        FireDelay = .44f;
        // A forgiving arc for close targets. A hard obstruction always stops the swing.
        if (!bContact)
            bContact = GetWorld()->SweepSingleByChannel(Hit, Muzzle, End, FQuat::Identity,
                ECC_Visibility, FCollisionShape::MakeSphere(24.f), Query);
        if (bContact) UAshFarmFoley::At(this, TEXT("KnifeHit"), Hit.ImpactPoint, .48f);
    }
    else
    {
        if (bBeam)
        {
            FireDelay = .08f;
            Heat = FMath::Min(1.f, Heat + .085f);
            bOverheated = Heat >= 1.f;
            if (bOverheated) UAshFarmFoley::Play(this, Voice.Empty, .52f);
            CoolingDelay = bOverheated ? LaserLockDelay : .28f;
        }
        else if (bPistol)
        {
            --PistolRounds;
            FireDelay = .32f;
        }
        else
        {
            --RifleRounds;
            FireDelay = .12f;
        }
        const FVector Target = bContact ? Hit.ImpactPoint : End;
        if (Tracer && !bBlockedBarrel && FVector::DistSquared(Origin, Target) > 90. * 90.)
        {
            Tracer->SetMaterial(0, bBeam ? Cyan : Amber);
            ExpeditionFX::Trail(Tracer, Muzzle, Target, bBeam ? 2.2 : .8);
            RayTime = bBeam ? .105f : .036f;
        }
    }
    if (bContact)
    {
        if (OutHit) *OutHit = Hit;
        ApplyImpact(Hit.GetActor(), bMelee ? 70.f : bBeam ? 22.f : bPistol ? 72.f : 35.f, &Hit);
    }
    return true;
}

void UExpeditionLoadoutComponent::CancelAttacks()
{
    StopReloadAudio();
    WeaponAudio.ResetTrigger();
    // Keep ShotSerial monotonic. The viewmodel treats any change as a new shot.
    ReloadTime = FireDelay = HitFlash = 0.f;
    RayTime = BurstTime = FlightTime = 0.f;
    if (Tracer) Tracer->SetHiddenInGame(true);
    if (Rocket) Rocket->SetHiddenInGame(true);
    if (Burst) Burst->SetHiddenInGame(true);
}

void UExpeditionLoadoutComponent::AdvanceEffects(float Seconds)
{
    if (BlastSparks) BlastSparks->Advance(Seconds);
    if (RayTime > 0.f && (RayTime -= Seconds) <= 0.f && Tracer)
        Tracer->SetHiddenInGame(true);
    if (BurstTime > 0.f && Burst)
    {
        BurstTime -= Seconds;
        if (BurstTime <= 0.f) Burst->SetHiddenInGame(true);
        else Burst->SetWorldScale3D(FVector(2.4 * BurstTime / ExpeditionFX::BurstDuration));
    }
    if (FlightTime <= 0.f) return;
    const float Step = FMath::Min(Seconds, FlightTime);
    FlightTime -= Step;
    const FVector Next = RocketLocation + RocketVelocity * Step;
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ExpeditionRocket), false, GetOwner());
    const bool bContact = GetWorld()->SweepSingleByChannel(Hit, RocketLocation, Next, FQuat::Identity,
        ECC_Visibility, FCollisionShape::MakeSphere(7.f), Query);
    // Only the travelling projectile can break a pane. The reticle and blast
    // radius cannot shatter other windows or score a second direct impact.
    auto* Windows = GetWorld()->GetSubsystem<UFarmWindowSystem>();
    const FVector Nose = Next + RocketVelocity.GetSafeNormal() * 7.;
    if ((Windows && Windows->Intercept(RocketLocation, Nose, Hit)) || bContact)
    {
        Detonate(Hit.Location, Hit.GetActor());
        return;
    }
    RocketLocation = Next;
    if (FlightTime <= 0.f) Detonate(Next, nullptr);
    else ExpeditionFX::Trail(Rocket, Next - RocketVelocity.GetSafeNormal() * 64., Next, 8.);
}

void UExpeditionLoadoutComponent::Detonate(const FVector& Origin, AActor* DirectHit)
{
    FlightTime = 0.f;
    UAshFarmFoley::At(this, TEXT("RocketBlast"), Origin, .74f);
    if (BlastSparks) BlastSparks->Ignite(Origin, ExpeditionFX::BlastRadius);
    if (Rocket) Rocket->SetHiddenInGame(true);
    if (Burst)
    {
        BurstTime = ExpeditionFX::BurstDuration;
        Burst->SetWorldLocation(Origin);
        Burst->SetWorldScale3D(FVector(2.4));
        Burst->SetHiddenInGame(false);
    }
    // Only a direct strike can trigger a trial counter or break a seal.
    // Other bodies in the blast shouldn't shield each other like a wall.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ExpeditionBlast), false, GetOwner());
    TArray<FOverlapResult> Nearby;
    FCollisionObjectQueryParams Types(ECC_WorldDynamic);
    Types.AddObjectTypesToQuery(ECC_Pawn);
    GetWorld()->OverlapMultiByObjectType(Nearby, Origin, FQuat::Identity, Types,
        FCollisionShape::MakeSphere(ExpeditionFX::BlastRadius), Query);
    auto CanTakeSplash = [](const AActor* Actor)
    {
        return IsValid(Actor) && (Actor->IsA<ACityInfected>() || Actor->IsA<ACityTitan>()
            || Actor->IsA<ATowerSerpent>() || Actor->IsA<ABasinAnimal>() || Actor->IsA<AEclipseSentry>()
            || (Actor->IsA<APawn>() && Actor->FindComponentByClass<UExpeditionLoadoutComponent>()));
    };
    for (const auto& Overlap : Nearby)
        if (CanTakeSplash(Overlap.GetActor())) Query.AddIgnoredActor(Overlap.GetActor());

    // Large creatures have several hit boxes. Keep the best exposed hit,
    // independent of the order returned by the physics scene.
    struct FExposure
    {
        float Distance = MAX_flt;
        FVector Point = FVector::ZeroVector;
    };
    TMap<AActor*, FExposure> Exposure;
    for (const FOverlapResult& Overlap : Nearby)
    {
        auto* Actor = Overlap.GetActor();
        auto* Shape = Overlap.GetComponent();
        if (!Shape || Actor == DirectHit || !CanTakeSplash(Actor)) continue;
        if (!Actor->IsA<APawn>() && Shape->GetCollisionResponseToChannel(ECC_Visibility) != ECR_Block) continue;
        const FVector Center = Shape->Bounds.Origin;
        if (GetWorld()->LineTraceTestByChannel(Origin, Center, ECC_Visibility, Query)) continue;
        const float Distance = FVector::Distance(Origin, Center);
        auto& Nearest = Exposure.FindOrAdd(Actor);
        if (Distance < Nearest.Distance) Nearest = {Distance, Center};
    }
    for (const auto& Entry : Exposure)
    {
        if (!IsValid(Entry.Key)) continue;
        const float Falloff = FMath::Min(1.f, Entry.Value.Distance / ExpeditionFX::BlastRadius);
        if (auto* Other = Entry.Key->FindComponentByClass<UExpeditionLoadoutComponent>())
            Other->ApplyCombatDamage(FMath::Lerp(90.f, 12.f, Falloff));
        else
        {
            FHitResult Contact;
            Contact.ImpactPoint = Entry.Value.Point;
            Contact.TraceStart = Origin;
            Contact.TraceEnd = Entry.Value.Point;
            Contact.ImpactNormal = (Origin - Entry.Value.Point).GetSafeNormal();
            ApplyImpact(Entry.Key, FMath::Lerp(150.f, 35.f, Falloff), &Contact);
        }
    }
    if (ABasinAnimal::BlastWildlife(GetWorld(), Origin, ExpeditionFX::BlastRadius, GetOwner(), &Query)) HitFlash = 1.f;
    if (auto* Other = IsValid(DirectHit) ? DirectHit->FindComponentByClass<UExpeditionLoadoutComponent>() : nullptr)
        Other->ApplyCombatDamage(200.f);
    else if (IsValid(DirectHit))
    {
        FHitResult Contact;
        Contact.ImpactPoint = Origin;
        Contact.TraceStart = Origin - RocketVelocity;
        Contact.TraceEnd = Origin;
        Contact.ImpactNormal = -RocketVelocity.GetSafeNormal();
        ApplyImpact(DirectHit, 200.f, &Contact);
    }

    // The shooter is ignored by the projectile sweeps and cover traces.
    // Resolve self injury last so a lethal blast still hits everyone else.
    const FVector Body = GetOwner()->GetActorLocation();
    const float Distance = FVector::Distance(Origin, Body);
    if (Distance <= ExpeditionFX::BlastRadius && !GetWorld()->LineTraceTestByChannel(Origin, Body, ECC_Visibility, Query))
        ApplyCombatDamage(FMath::Lerp(90.f, 12.f, Distance / ExpeditionFX::BlastRadius));
}
