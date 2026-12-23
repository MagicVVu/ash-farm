#include "ExpeditionLoadout.h"
#include "CityInfected.h"
#include "CitySupplies.h"
#include "Sound/SoundWave.h"

#include "AshFarmInventorySubsystem.h"
#include "CharacterAppearanceComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FarmGameMode.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"

namespace Expedition
{
    constexpr int32 MagazineSize = 30;
    constexpr int32 LauncherCapacity = 1;
    constexpr int32 MaxCartridges = 300;
    constexpr int32 MaxRockets = 10;
    constexpr int32 MaxMedkits = 6;

    AFarmPlayerController* ControllerFor(const AActor* Owner)
    {
        const auto* Pawn = Cast<APawn>(Owner);
        return Pawn ? Cast<AFarmPlayerController>(Pawn->GetController()) : nullptr;
    }

    void Fill(int32& Rounds, int32& Reserve, int32 Capacity)
    {
        const int32 Insertion = FMath::Min(Capacity - Rounds, Reserve);
        Rounds += Insertion;
        Reserve -= Insertion;
    }

    int32 Collect(int32& Count, int32 Amount, int32 Limit)
    {
        const int32 Added = FMath::Min(Amount, Limit - Count);
        Count += Added;
        return Added;
    }
}

UExpeditionLoadoutComponent::UExpeditionLoadoutComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void UExpeditionLoadoutComponent::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Player = Cast<ACharacter>(GetOwner()))
        Player->LandedDelegate.AddUniqueDynamic(this, &UExpeditionLoadoutComponent::HandleLanding);
    RecoveryPoint = GetOwner()->GetActorTransform();
    // Main replaces and translates the moving floor after BeginPlay. Wait for
    // CharacterMovement to resolve its base before recording the courtyard.
    if (UGameplayStatics::GetCurrentLevelName(this,true)==TEXT("Main"))
        GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this]()
        {
            if (IsValid(GetOwner()) && !IsDowned()) RecoveryPoint=GetOwner()->GetActorTransform();
        }));
    // Load once per loadout. Continuous fire must not synchronously read assets.
    for (const TCHAR* Name : {TEXT("Knife"),TEXT("Rifle"),TEXT("Rocket"),TEXT("Laser"),
                               TEXT("Reload"),TEXT("Pickup"),TEXT("Heal")})
    {
        const auto Path=FString::Printf(TEXT("/Game/0_/Combat/Arsenal/S_%s.S_%s"),Name,Name);
        Cues.Add(LoadObject<USoundWave>(nullptr,*Path));
    }
    AttachWeapon();
    InitEffects();
}

void UExpeditionLoadoutComponent::PlayCue(int32 Index) const
{
    if (!Cues.IsValidIndex(Index) || !Cues[Index]) return;
    const float Gain=Index==3?.28f:Index==1?.46f:.64f;
    UGameplayStatics::PlaySound2D(this,Cues[Index],Gain,1.f+(ShotSerial%5-2)*.012f);
}

void UExpeditionLoadoutComponent::PlayPickup() const { PlayCue(5); }

void UExpeditionLoadoutComponent::TickComponent(float Seconds, ELevelTick Type, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(Seconds, Type, TickFunction);
    const float SimSeconds = Seconds;
    // Field controls and basin encounters keep their real cadence at 2x/4x farm speed.
    Seconds /= FMath::Max(.01f, UGameplayStatics::GetGlobalTimeDilation(this));
    auto Decay = [Seconds](float& Time) { Time = FMath::Max(0.f, Time - Seconds); };
    Decay(Invulnerability);
    Decay(LandingTime);
    Decay(FireDelay);
    Decay(CoolingDelay);
    HitFlash = FMath::Max(0.f, HitFlash - Seconds * 6.f);
    DamageFlash = FMath::Max(0.f, DamageFlash - Seconds * 3.f);
    if (CoolingDelay == 0.f)
    {
        Heat = FMath::Max(0.f, Heat - Seconds * .40f);
        if (Heat <= .2f) bOverheated = false;
    }
    if (IsReloading())
    {
        Decay(ReloadTime);
        if (!IsReloading()) FinishReload();
    }
    if (IsDowned())
    {
        Decay(DownTime);
        if (DownTime == 0.f) Recover();
    }
    else if (SimSeconds > 0.f) UpdateSurvival(SimSeconds, Seconds);
    AdvanceEffects(Seconds);
}

float UExpeditionLoadoutComponent::GetMaxStamina() const
{
    auto Penalty = [](float Reserve)
    {
        return Reserve > LowNeed ? 0.f : 12.f + 20.f * (1.f - Reserve / LowNeed);
    };
    return 100.f - Penalty(GetHunger()) - Penalty(GetThirst());
}

void UExpeditionLoadoutComponent::SpendStamina(float Cost)
{
    Stamina = FMath::Max(0.f, Stamina - Cost);
    if (Stamina == 0.f) bExhausted = true;
    RestDelay = 1.25f;
}

void UExpeditionLoadoutComponent::ExertForClimb(bool bVault)
{
    // Charged once at takeoff. Keep jumps available even when winded so
    // the player can always climb out of a confined space.
    const double Effort = bVault ? 1.5 : 1.;
    Hunger = FMath::Max(0., Hunger - .12 * Effort);
    Thirst = FMath::Max(0., Thirst - .20 * Effort);
    SpendStamina(float(8. * Effort));
}

void UExpeditionLoadoutComponent::UpdateSurvival(float SimSeconds, float RealSeconds)
{
    const auto* PC = Expedition::ControllerFor(GetOwner());
    const auto* Rules = GetWorld()->GetAuthGameMode<AFarmGameMode>();
    if (!PC || !Rules || !Rules->GetRate()) return;

    // Follow the same clock as crops, including rest and accelerated days.
    // Only ground velocity counts towards distance. Lifts, respawns and
    // vehicles can move the pawn several city blocks in a single frame.
    const double Hours = SimSeconds * 24. / FMath::Max(1.f, Rules->DaySeconds);
    const auto* Player = Cast<ACharacter>(GetOwner());
    const auto* Move = Player ? Player->GetCharacterMovement() : nullptr;
    const bool OnFoot = Move && Move->IsMovingOnGround() && !PC->IsDriving() && !PC->IsJetpackActive();
    const double Speed = OnFoot ? Move->Velocity.Size2D() : 0.;
    const bool Running = Speed > 10. && PC->IsSprinting() && !bExhausted;
    const double Metres = Speed * .01 * SimSeconds;
    const double Effort = Metres * (Running ? 2. : 1.);
    Hunger = FMath::Max(0., Hunger - 5. * Hours - .0125 * Effort);
    Thirst = FMath::Max(0., Thirst - 7.5 * Hours - .020 * Effort);

    // Sprint and recovery use the control clock, like reloading. A recovery
    // threshold prevents rapid on/off toggling while Shift is held.
    const float Capacity = GetMaxStamina();
    Stamina = FMath::Min(Stamina, Capacity);
    if (Running) SpendStamina(6.f * RealSeconds);
    else
    {
        const float Rest = FMath::Max(0.f, RealSeconds - RestDelay);
        RestDelay = FMath::Max(0.f, RestDelay - RealSeconds);
        Stamina = FMath::Min(Capacity, Stamina + Rest * 14.f * (Capacity / 100.f));
        if (Stamina >= 25.f) bExhausted = false;
    }

    // Each need has its own damage clock. Eating must not postpone dehydration.
    auto Pulses = [SimSeconds](double Reserve, float& Elapsed)
    {
        Elapsed = Reserve <= CriticalNeed ? Elapsed + SimSeconds : 0.f;
        const int32 Count = FMath::FloorToInt(Elapsed / 5.f);
        Elapsed -= Count * 5.f;
        return Count;
    };
    const float Damage = 2.f * Pulses(Hunger, HungerDamageTime) + 3.f * Pulses(Thirst, ThirstDamageTime);
    if (Damage > 0.f) ApplyInjury(Damage, false);
}

bool UExpeditionLoadoutComponent::CanAct() const
{
    if (IsDowned()) return false;
    const auto* PC = Expedition::ControllerFor(GetOwner());
    return !PC || (!PC->IsDriving() && !PC->IsJetpackActive());
}

bool UExpeditionLoadoutComponent::Owns(EFieldWeapon Slot) const
{
    return Unlocked.Contains(Slot);
}

bool UExpeditionLoadoutComponent::Equip(EFieldWeapon Slot)
{
    if (!CanAct() || !Owns(Slot)) return false;
    if (Equipped == Slot) return true;
    Equipped = Slot;
    ReloadTime = 0.f; // Stowing before completion leaves both counts untouched.
    AttachWeapon();
    return true;
}

bool UExpeditionLoadoutComponent::Cycle(int32 Step)
{
    if (Step == 0) return false;
    constexpr int32 Count = int32(EFieldWeapon::Laser) + 1;
    const int32 Direction = Step > 0 ? 1 : -1;
    for (int32 I = 1; I < Count; ++I)
    {
        const EFieldWeapon Slot = EFieldWeapon((int32(Equipped) + Direction * I + Count) % Count);
        if (Owns(Slot)) return Equip(Slot);
    }
    return false;
}

FString UExpeditionLoadoutComponent::GetWeaponName() const
{
    switch (Equipped)
    {
        case EFieldWeapon::Rifle: return TEXT("Carbine");
        case EFieldWeapon::Launcher: return TEXT("Rocket launcher");
        case EFieldWeapon::Laser: return TEXT("Laser cannon");
        default: return TEXT("Field knife");
    }
}

int32 UExpeditionLoadoutComponent::GetCapacity() const
{
    return Equipped == EFieldWeapon::Rifle ? Expedition::MagazineSize
        : Equipped == EFieldWeapon::Launcher ? Expedition::LauncherCapacity : 0;
}

int32 UExpeditionLoadoutComponent::GetMagazine() const
{
    return Equipped == EFieldWeapon::Rifle ? RifleRounds : Equipped == EFieldWeapon::Launcher ? Rockets : 0;
}

int32 UExpeditionLoadoutComponent::GetReserve() const
{
    return Equipped == EFieldWeapon::Rifle ? RifleStock : Equipped == EFieldWeapon::Launcher ? RocketStock : 0;
}

float UExpeditionLoadoutComponent::ReloadDuration() const
{
    return Equipped == EFieldWeapon::Launcher ? 2.2f : 1.45f;
}

float UExpeditionLoadoutComponent::GetReloadProgress() const
{
    return IsReloading() ? 1.f - ReloadTime / ReloadDuration() : 0.f;
}

bool UExpeditionLoadoutComponent::Reload()
{
    if (!CanAct() || IsReloading() || GetReserve() <= 0 || GetMagazine() >= GetCapacity()) return false;
    ReloadTime = ReloadDuration();
    PlayCue(4);
    return true;
}

void UExpeditionLoadoutComponent::FinishReload()
{
    if (Equipped == EFieldWeapon::Rifle) Expedition::Fill(RifleRounds, RifleStock, GetCapacity());
    if (Equipped == EFieldWeapon::Launcher) Expedition::Fill(Rockets, RocketStock, GetCapacity());
}

void UExpeditionLoadoutComponent::SetWeaponHidden(bool bHide)
{
    bWeaponHidden = bHide;
    if (WeaponMesh) WeaponMesh->SetHiddenInGame(bHide || IsDowned());
}

void UExpeditionLoadoutComponent::AttachWeapon()
{
    auto* Character = Cast<ACharacter>(GetOwner());
    if (!Character) return;
    auto* Body = Character->GetMesh();
    auto* Appearance = Character->FindComponentByClass<UCharacterAppearanceComponent>();
    if (Appearance && Appearance->GetAppearanceMesh()) Body = Appearance->GetAppearanceMesh();
    if (!Body || !Body->GetSkeletalMeshAsset()) return;

    const TCHAR* Model = TEXT("Knife");
    if (Equipped == EFieldWeapon::Rifle) Model = TEXT("Rifle");
    if (Equipped == EFieldWeapon::Launcher) Model = TEXT("Rocket");
    if (Equipped == EFieldWeapon::Laser) Model = TEXT("Laser");
    const FString Package = FString::Printf(TEXT("/Game/0_/Combat/Arsenal/SM_FP_%s"), Model);
    UStaticMesh* Mesh = FPackageName::DoesPackageExist(Package)
        ? LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".SM_FP_") + Model)) : nullptr;
    const bool bLegacyRifle = !Mesh && Equipped == EFieldWeapon::Rifle;
    if (bLegacyRifle) Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/0_/Combat/SM_AssaultRifle.SM_AssaultRifle"));
    if (!WeaponMesh)
    {
        WeaponMesh = NewObject<UStaticMeshComponent>(Character, TEXT("FieldWeapon"));
        WeaponMesh->SetupAttachment(Body, Body->DoesSocketExist(TEXT("Wrist.R")) ? TEXT("Wrist.R") : TEXT("hand_r"));
        WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        WeaponMesh->SetGenerateOverlapEvents(false);
        WeaponMesh->SetCanEverAffectNavigation(false);
        WeaponMesh->SetRelativeLocation(FVector(9, 5, 1));
        WeaponMesh->SetRelativeRotation(FRotator(2, 2, 0));
        WeaponMesh->RegisterComponent();
    }
    WeaponMesh->SetStaticMesh(Mesh);
    WeaponMesh->SetRelativeScale3D(FVector(bLegacyRifle ? .55 : 1.));
    SetWeaponHidden(bWeaponHidden);
}

bool UExpeditionLoadoutComponent::TakeHit(float Damage, AActor* InstigatorActor)
{
    return CanAct() && ApplyCombatDamage(Damage);
}

bool UExpeditionLoadoutComponent::TakeInfectedHit(float Damage, AActor* Source)
{
    // This exception is only for infected attacks that actually reached a
    // flying player. Keep normal hits and field actions gated by CanAct().
    if (!IsValid(Source) || !Source->IsA<ACityInfected>() || Source->GetWorld()!=GetWorld()) return false;
    const auto* PC = Expedition::ControllerFor(GetOwner());
    if (!PC || !PC->Exploring() || PC->IsDriving() || (PC->Terminal && PC->Terminal->Modal())) return false;
    return ApplyCombatDamage(Damage);
}

bool UExpeditionLoadoutComponent::ApplyCombatDamage(float Damage)
{
    if (IsDowned() || Invulnerability > 0.f || !FMath::IsFinite(Damage) || Damage <= 0.f) return false;
    ApplyInjury(Damage);
    return true;
}

float UExpeditionLoadoutComponent::FallDamage(float DownSpeed, float GravityZ)
{
    if (!FMath::IsFinite(DownSpeed) || !FMath::IsFinite(GravityZ) ||
        DownSpeed <= 0.f || GravityZ >= -UE_SMALL_NUMBER) return 0.f;
    const float Height = FMath::Square(DownSpeed) / (-2.f * GravityZ);
    return FMath::GetMappedRangeValueClamped(FVector2f(300.f,1500.f), FVector2f(0.f,100.f), Height);
}

void UExpeditionLoadoutComponent::HandleLanding(const FHitResult& Hit)
{
    // Landed fires before CharacterMovement clears the vertical velocity.
    // Taking a combat hit mid-fall must not make a lethal landing harmless.
    const auto* Player = CastChecked<ACharacter>(GetOwner());
    const auto* Move = Player->GetCharacterMovement();
    if (!CanAct() || !Move || !Move->IsFalling() || !Hit.IsValidBlockingHit()) return;
    const float Damage = FallDamage(-Move->Velocity.Z, Move->GetGravityZ());
    if (Damage <= UE_KINDA_SMALL_NUMBER) return;
    LandingTime = LandingDuration = FMath::Min(.6f, .14f + Damage * .006f);
    ApplyInjury(Damage);
}

float UExpeditionLoadoutComponent::LandingKick() const
{
    if (LandingTime <= 0.f) return 0.f;
    const float Phase = 1.f - LandingTime / LandingDuration;
    return LandingDuration * 4.f * FMath::Sin(2.f * PI * Phase) * (1.f - Phase);
}

void UExpeditionLoadoutComponent::ApplyInjury(float Damage, bool bPhysical)
{
    Health = FMath::Max(0.f, Health - Damage);
    // Metabolic damage does not grant protection against enemy attacks.
    if (bPhysical) Invulnerability = .8f;
    DamageFlash = 1.f;
    if (IsDowned())
    {
        DownTime = 4.f;
        CancelAttacks();
        if (auto* PC = Expedition::ControllerFor(GetOwner())) PC->PrepareForKnockdown();
        if (WeaponMesh) WeaponMesh->SetHiddenInGame(true);
        if (auto* Player = Cast<ACharacter>(GetOwner()))
        {
            auto* Movement = Player->GetCharacterMovement();
            Movement->StopMovementImmediately();
            Movement->DisableMovement();
            if (auto* Controller = Player->GetController()) Controller->StopMovement();
        }
    }
}

bool UExpeditionLoadoutComponent::ReceiveCare()
{
    if (!CanAct() || IsReloading() || Health>=100.f) return false;
    Health=100.f;
    PlayCue(6);
    return true;
}

bool UExpeditionLoadoutComponent::PackProvision(UAshFarmInventorySubsystem* Stock,FName ResourceId)
{
    if (!Stock || !CanAct() || GetCarryQuantity(ResourceId)>=999 ||
        (ResourceId!="Water" && !Stock->HasCategory(ResourceId,"Food"))) return false;
    if (Stock->RemoveResource(ResourceId,1)!=1) return false;
    ++Carry.FindOrAdd(ResourceId);
    return true;
}

bool UExpeditionLoadoutComponent::CanConsumeProvision(FName ResourceId) const
{
    if (!CanAct() || IsReloading() || GetCarryQuantity(ResourceId) <= 0) return false;
    // Avoid spending a whole portion on an invisible fraction of a point.
    if (ResourceId == "Water") return Thirst <= 99.;
    for (int32 I=1; I<FCitySupplyInfo::FoodSlots; ++I)
        if (FCitySupplyInfo::Get(ECitySupply(I)).Id == ResourceId) return Hunger <= 99.;
    return false;
}

bool UExpeditionLoadoutComponent::ConsumeProvision(FName ResourceId)
{
    if (!CanConsumeProvision(ResourceId)) return false;
    for (int32 I=0;I<FCitySupplyInfo::FoodSlots;++I)
    {
        const auto& Food=FCitySupplyInfo::Get(ECitySupply(I));
        if (Food.Id!=ResourceId) continue;
        if (--Carry.FindChecked(ResourceId)==0) Carry.Remove(ResourceId);
        const bool Drink = ECitySupply(I) == ECitySupply::Water;
        double& Reserve = Drink ? Thirst : Hunger;
        Reserve = FMath::Min(100., Reserve + Food.Restore);
        if (Reserve > CriticalNeed) (Drink ? ThirstDamageTime : HungerDamageTime) = 0.f;
        return true;
    }
    return false;
}

bool UExpeditionLoadoutComponent::UseMedkit()
{
    if (!CanAct() || Medkits == 0 || Health >= 100.f || IsReloading()) return false;
    --Medkits;
    PlayCue(6);
    Health = FMath::Min(100.f, Health + 40.f);
    return true;
}

void UExpeditionLoadoutComponent::Recover()
{
    auto* Pawn = Cast<APawn>(GetOwner());
    if (!Pawn) return;
    // Occupied spawn? Try adjacent points on the same courtyard, with collision checks.
    const FRotator Rotation = RecoveryPoint.Rotator();
    bool bPlaced = false;
    for (const FVector& Offset : {FVector::ZeroVector, FVector(140,0,0), FVector(0,140,0),
                                  FVector(-140,0,0), FVector(0,-140,0), FVector(0,0,160)})
    {
        if (Pawn->TeleportTo(RecoveryPoint.GetLocation() + Offset, Rotation))
        {
            bPlaced = true;
            break;
        }
    }
    if (!bPlaced)
    {
        DownTime = .5f;
        return;
    }
    if (auto* Player = Cast<ACharacter>(Pawn))
    {
        auto* Movement = Player->GetCharacterMovement();
        Movement->StopMovementImmediately();
        Movement->SetMovementMode(MOVE_Walking);
    }
    if (auto* Controller = Pawn->GetController()) Controller->SetControlRotation(Rotation);
    UE_LOG(LogTemp, Display, TEXT("Field extraction requested %s, arrived %s"), *RecoveryPoint.GetLocation().ToString(), *Pawn->GetActorLocation().ToString());
    // Restock only after placement succeeds. The carry limits include loaded rounds.
    if (Owns(EFieldWeapon::Rifle))
    {
        RifleRounds = Expedition::MagazineSize;
        RifleStock = Expedition::MaxCartridges - RifleRounds;
    }
    if (Owns(EFieldWeapon::Launcher))
    {
        Rockets = Expedition::LauncherCapacity;
        RocketStock = Expedition::MaxRockets - Rockets;
    }
    Heat = 0.f;
    CoolingDelay = 0.f;
    bOverheated = false;
    Health = 100.f;
    Hunger = FMath::Max(50., Hunger);
    Thirst = FMath::Max(50., Thirst);
    Stamina = 100.f;
    bExhausted = false;
    RestDelay = HungerDamageTime = ThirstDamageTime = 0.f;
    Invulnerability = 3.f;
    SetWeaponHidden(bWeaponHidden);
}

int32 UExpeditionLoadoutComponent::Loot(FName ResourceId, int32 Quantity)
{
    if (ResourceId.IsNone() || Quantity <= 0 || !CanAct()) return 0;
    if (ResourceId == TEXT("Weapon_Rifle") || ResourceId == TEXT("Weapon_Launcher") || ResourceId == TEXT("Weapon_Laser"))
    {
        const EFieldWeapon Slot = ResourceId == TEXT("Weapon_Rifle") ? EFieldWeapon::Rifle
            : ResourceId == TEXT("Weapon_Launcher") ? EFieldWeapon::Launcher : EFieldWeapon::Laser;
        if (Owns(Slot)) return 0;
        Unlocked.Add(Slot);
        if (Equipped == EFieldWeapon::Knife || Slot == EFieldWeapon::Rifle) Equip(Slot);
        return 1;
    }
    if (ResourceId == TEXT("Ammo_556"))
    {
        const int32 Added = Expedition::Collect(RifleStock, Quantity, Expedition::MaxCartridges - RifleRounds);
        if (RifleRounds == 0 && !IsReloading()) Expedition::Fill(RifleRounds, RifleStock, Expedition::MagazineSize);
        return Added;
    }
    if (ResourceId == TEXT("Ammo_Rocket"))
    {
        const int32 Added = Expedition::Collect(RocketStock, Quantity, Expedition::MaxRockets - Rockets);
        if (Rockets == 0 && !IsReloading() && FlightTime == 0.f)
            Expedition::Fill(Rockets, RocketStock, Expedition::LauncherCapacity);
        return Added;
    }
    if (ResourceId == TEXT("Medkit")) return Expedition::Collect(Medkits, Quantity, Expedition::MaxMedkits);
    return Expedition::Collect(Carry.FindOrAdd(ResourceId), Quantity, 999);
}

int32 UExpeditionLoadoutComponent::Deposit(UAshFarmInventorySubsystem* Inventory,FName ResourceId)
{
    if (!Inventory || ResourceId.IsNone() || ResourceId==TEXT("Weapon_Rifle") || ResourceId==TEXT("Ammo_556")) return 0;
    const int32 Held=GetCarryQuantity(ResourceId);
    if (Held<=0) return 0;
    if (!Inventory->HasResource(ResourceId))
    {
        FAshFarmResourceDefinition Definition;
        Definition.ResourceId=ResourceId;
        Definition.Category=ResourceId==TEXT("Water")?TEXT("Water"):ResourceId.ToString().StartsWith(TEXT("Seed_"))?TEXT("Seed"):TEXT("Material");
        Definition.DisplayName=FText::FromName(ResourceId);
        if (!Inventory->RegisterResource(Definition)) return 0;
    }
    const int32 Accepted=Inventory->AddResource(ResourceId,Held);
    if (Accepted>0)
    {
        int32& Count=Carry.FindChecked(ResourceId);
        Count-=Accepted;
        if (Count<=0) Carry.Remove(ResourceId);
    }
    return Accepted;
}

int32 UExpeditionLoadoutComponent::DepositAll(UAshFarmInventorySubsystem* Inventory)
{
    if (!Inventory) return 0;
    TArray<FName> Snapshot;
    Carry.GetKeys(Snapshot);
    int32 Accepted=0;
    for (FName Id:Snapshot) Accepted+=Deposit(Inventory,Id);
    return Accepted;
}

int32 UExpeditionLoadoutComponent::GetCarryQuantity(FName ResourceId) const
{
    return Carry.FindRef(ResourceId);
}
