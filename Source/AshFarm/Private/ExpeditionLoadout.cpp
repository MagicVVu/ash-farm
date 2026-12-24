#include "ExpeditionLoadout.h"
#include "CityInfected.h"
#include "CitySupplies.h"
#include "CitySupplyArt.h"
#include "FieldWeaponInfo.h"
#include "AshFarmFoley.h"
#include "ItemFoley.h"

#include "AshFarmInventorySubsystem.h"
#include "CharacterAppearanceComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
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
    constexpr int32 PistolCapacity = 7;
    constexpr int32 MaxCartridges = 300;
    constexpr int32 MaxRockets = 10;
    constexpr int32 MaxPistolRounds = 70;
    constexpr int32 MaxMedkits = 9;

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
    RifleRounds = Expedition::MagazineSize;
    Rockets = Expedition::LauncherCapacity;
    PistolRounds = Expedition::PistolCapacity;
}

void UExpeditionLoadoutComponent::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Player = Cast<ACharacter>(GetOwner()))
        Player->LandedDelegate.AddUniqueDynamic(this, &UExpeditionLoadoutComponent::HandleLanding);
    // Keep the starter supplies on the player. The six established plots
    // each need a bottle. Packing seeds does not advance lab research.
    for (int32 I=0; I<FCitySupplyInfo::FoodSlots; ++I)
    {
        const FName Id=FCitySupplyInfo::Food(I).Id;
        Carry.Add(Id,Id=="Water"?6:2);
    }
    for (const TCHAR* Seed : {TEXT("Seed_Carrot"),TEXT("Seed_Cabbage"),TEXT("Seed_Potato"),
                             TEXT("Seed_Corn"),TEXT("Seed_Beet")})
        Carry.Add(Seed,2);
    // Include a display trophy without advancing the encounter or spawning a cache.
    Carry.Add("Maw_Trophy",1);
    RecoveryPoint = GetOwner()->GetActorTransform();
    // Main replaces and translates the moving floor after BeginPlay. Wait for
    // CharacterMovement to resolve its base before recording the courtyard.
    if (UGameplayStatics::GetCurrentLevelName(this,true)==TEXT("Main"))
        GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this]()
        {
            if (IsValid(GetOwner()) && !IsDowned()) RecoveryPoint=GetOwner()->GetActorTransform();
        }));
    AttachWeapon();
    InitEffects();
}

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
    const auto* PC = Expedition::ControllerFor(GetOwner());
    // Visibility of the third-person mesh alone is not a holster event.
    const bool bInHands = !bHolstered && !HeldCount && PC && PC->HasFieldControl();
    const FName Handling = WeaponAudio.Update(Equipped, bInHands, Seconds);
    if (!Handling.IsNone()) UAshFarmFoley::Play(this, Handling, .43f);
    if (!bInHands && ReloadAudio.IsValid()) StopReloadAudio();
    HitFlash = FMath::Max(0.f, HitFlash - Seconds * 6.f);
    DamageFlash = FMath::Max(0.f, DamageFlash - Seconds * 2.f);
    RecoveryFade = FMath::Max(0.f, RecoveryFade - Seconds * 2.f);
    if (CoolingDelay == 0.f && !(IsReloading() && Equipped == EFieldWeapon::Laser))
    {
        Heat = FMath::Max(0.f, Heat - Seconds * LaserCoolingRate);
        if (bOverheated && Heat <= LaserRestartHeat)
        {
            bOverheated = false;
            if (Equipped == EFieldWeapon::Laser && bInHands)
                UAshFarmFoley::Play(this, FWeaponFoley::Bank(Equipped).Reload, .44f);
        }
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
    if (PC && Seconds > 0.f && !IsDowned())
        PlayerAudio.Update(*PC, Seconds, Stamina / GetMaxStamina());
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
    PlayerAudio.TakeOff(this, bVault);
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
    if (!PC || !Rules || !Rules->GetRate() || PC->ReadingFirstControls()) return;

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
    return int32(Slot) < FieldWeapons::Count;
}

void UExpeditionLoadoutComponent::StowWeapon()
{
    StopReloadAudio();
    WeaponAudio.ResetTrigger();
    bHolstered=true;
    ReloadTime=0.f;
    SetWeaponHidden(bWeaponHidden);
}

bool UExpeditionLoadoutComponent::AssignSlot(int32 Slot, EFieldWeapon Weapon)
{
    if ((Slot!=0 && Slot!=1) || !Owns(Weapon) || !CanAct()) return false;
    if (Slots[Slot]==Weapon) return true;
    if (Slots[1-Slot]==Weapon) Swap(Slots[0],Slots[1]);
    else Slots[Slot]=Weapon;
    if (Equipped!=Slots[0] && Equipped!=Slots[1]) StowWeapon();
    return true;
}

bool UExpeditionLoadoutComponent::Equip(EFieldWeapon Slot)
{
    if (!CanAct() || !Owns(Slot) || HeldCount>0) return false;
    if (Slot!=Slots[0] && Slot!=Slots[1] && !AssignSlot(1,Slot)) return false;
    if (Equipped==Slot && !bHolstered) return true;
    StopReloadAudio();
    WeaponAudio.ResetTrigger();
    bHolstered=false;
    Equipped=Slot;
    ReloadTime=0.f;
    AttachWeapon();
    return true;
}

bool UExpeditionLoadoutComponent::Cycle(int32 Step)
{
    if (!Step || !CanAct() || HeldCount>0) return false;
    const int32 Next=bHolstered ? (Step>0?0:1) : (Equipped==Slots[0]?1:0);
    return Equip(Slots[Next]);
}

bool UExpeditionLoadoutComponent::TakeInHand(FName Id, int32 Quantity)
{
    if (HeldCount || Quantity<=0 || Quantity>999 || !CanAct() || !FCitySupplyInfo::FindFood(Id)) return false;
    StowWeapon();
    HeldItem=Id;
    HeldCount=Quantity;
    ItemFoley::Pick(this,Id);
    if (WeaponMesh)
    {
        if (!HeldMesh)
        {
            HeldMesh=NewObject<UStaticMeshComponent>(GetOwner());
            HeldMesh->SetupAttachment(WeaponMesh);
            HeldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            HeldMesh->SetGenerateOverlapEvents(false);
            HeldMesh->SetCanEverAffectNavigation(false);
            HeldMesh->RegisterComponent();
        }
        CitySupplyArt::InHand(HeldMesh,Id);
        SetWeaponHidden(bWeaponHidden);
    }
    return true;
}

bool UExpeditionLoadoutComponent::PressSlot(int32 Slot)
{
    if ((Slot!=0 && Slot!=1) || !CanAct()) return false;
    if (HeldCount>0)
    {
        // A uses one portion, B keeps the entire balance. A full pack never loses a serving.
        if (Slot==0)
        {
            if (!RestoreNeed(HeldItem)) return false;
            --HeldCount;
        }
        else
        {
            const int32 Added=Expedition::Collect(Carry.FindOrAdd(HeldItem),HeldCount,999);
            if (!Added) return false;
            HeldCount-=Added;
            ItemFoley::Pick(this,HeldItem,.52f);
            UAshFarmFoley::Play(this,"PackItem",.33f);
        }
        if (!HeldCount)
        {
            HeldItem=NAME_None;
            SetWeaponHidden(bWeaponHidden);
        }
        return true;
    }
    if (!bHolstered && Slots[Slot]==Equipped)
    {
        StowWeapon();
        return true;
    }
    return Equip(Slots[Slot]);
}

FString UExpeditionLoadoutComponent::GetWeaponName() const
{
    return FieldWeapons::Get(Equipped).Label;
}

int32 UExpeditionLoadoutComponent::GetCapacity() const
{
    return Equipped == EFieldWeapon::Rifle ? Expedition::MagazineSize
        : Equipped == EFieldWeapon::DesertEagle ? Expedition::PistolCapacity
        : Equipped == EFieldWeapon::Launcher ? Expedition::LauncherCapacity : 0;
}

int32 UExpeditionLoadoutComponent::GetMagazine() const
{
    return Equipped == EFieldWeapon::Rifle ? RifleRounds
        : Equipped == EFieldWeapon::DesertEagle ? PistolRounds
        : Equipped == EFieldWeapon::Launcher ? Rockets : 0;
}

int32 UExpeditionLoadoutComponent::GetReserve() const
{
    return Equipped == EFieldWeapon::Rifle ? RifleStock
        : Equipped == EFieldWeapon::DesertEagle ? PistolStock
        : Equipped == EFieldWeapon::Launcher ? RocketStock : 0;
}

float UExpeditionLoadoutComponent::ReloadDuration() const
{
    if (Equipped == EFieldWeapon::Laser) return 1.05f;
    return Equipped == EFieldWeapon::Launcher ? 2.2f : Equipped == EFieldWeapon::DesertEagle ? 1.15f : 1.45f;
}

float UExpeditionLoadoutComponent::GetReloadProgress() const
{
    return IsReloading() ? 1.f - ReloadTime / ReloadDuration() : 0.f;
}

float UExpeditionLoadoutComponent::GetServiceProgress() const
{
    if (IsReloading()) return GetReloadProgress();
    if (Equipped != EFieldWeapon::Laser || !bOverheated) return 0.f;
    constexpr float Duration = LaserLockDelay + (1.f - LaserRestartHeat) / LaserCoolingRate;
    const float Remaining = CoolingDelay + (Heat - LaserRestartHeat) / LaserCoolingRate;
    return FMath::Clamp(1.f - Remaining / Duration, 0.f, 1.f);
}

bool UExpeditionLoadoutComponent::Reload()
{
    if (!CanAct() || bHolstered || IsReloading()) return false;
    if (Equipped == EFieldWeapon::Laser)
    {
        // A manual vent cannot bypass a full thermal lock.
        if (bOverheated || Heat <= 0.f) return false;
    }
    else if (GetMagazine() >= GetCapacity()) return false;
    else if (GetReserve() <= 0)
    {
        if (GetMagazine() == 0) UAshFarmFoley::Play(this, FWeaponFoley::Bank(Equipped).Empty, .48f);
        return false;
    }
    ReloadTime = ReloadDuration();
    ReloadAudio = UAshFarmFoley::Play(this, FWeaponFoley::Bank(Equipped).Reload, .58f);
    return true;
}

void UExpeditionLoadoutComponent::StopReloadAudio()
{
    if (auto* Audio = ReloadAudio.Get()) Audio->FadeOut(.04f, 0.f);
    ReloadAudio.Reset();
}

void UExpeditionLoadoutComponent::FinishReload()
{
    ReloadAudio.Reset();
    if (Equipped == EFieldWeapon::Rifle) Expedition::Fill(RifleRounds, RifleStock, GetCapacity());
    if (Equipped == EFieldWeapon::Launcher) Expedition::Fill(Rockets, RocketStock, GetCapacity());
    if (Equipped == EFieldWeapon::DesertEagle) Expedition::Fill(PistolRounds, PistolStock, GetCapacity());
    if (Equipped == EFieldWeapon::Laser) Heat = CoolingDelay = 0.f;
}

void UExpeditionLoadoutComponent::SetWeaponHidden(bool bHide)
{
    bWeaponHidden = bHide;
    if (HeldMesh) HeldMesh->SetHiddenInGame(bHide || IsDowned() || !HeldCount);
    if (WeaponMesh) WeaponMesh->SetHiddenInGame(bHide || IsDowned() || bHolstered);
}

void UExpeditionLoadoutComponent::AttachWeapon()
{
    auto* Character = Cast<ACharacter>(GetOwner());
    if (!Character) return;
    auto* Body = Character->GetMesh();
    auto* Appearance = Character->FindComponentByClass<UCharacterAppearanceComponent>();
    if (Appearance && Appearance->GetAppearanceMesh()) Body = Appearance->GetAppearanceMesh();
    if (!Body || !Body->GetSkeletalMeshAsset()) return;

    const TCHAR* Model = FieldWeapons::Get(Equipped).Asset;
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
    UAshFarmFoley::Play(this, Damage >= 25.f ? "HitArmor" : "HitCoat", .49f);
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
    const float Speed = -Move->Velocity.Z;
    const float Damage = FallDamage(Speed, Move->GetGravityZ());
    if (Speed >= 180.f)
    {
        const bool Hard = Speed * Speed >= 1400.f * FMath::Abs(Move->GetGravityZ());
        UAshFarmFoley::Play(this, Hard ? "LandHeavy" : "LandLight",
            FMath::Clamp(Speed / 1550.f, .25f, .72f), Hard ? .96f : 1.f);
    }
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
    PlayerAudio.Injured(this, Damage, IsDowned(), bPhysical);
    // Metabolic damage does not grant protection against enemy attacks.
    if (bPhysical) Invulnerability = .8f;
    DamageFlash = bPhysical || IsDowned() ? 1.f : FMath::Max(DamageFlash,.65f);
    if (IsDowned())
    {
        DownTime = DownDuration;
        CancelAttacks();
        if (auto* PC = Expedition::ControllerFor(GetOwner())) PC->PrepareForKnockdown();
        SetWeaponHidden(bWeaponHidden);
        if (auto* Player = Cast<ACharacter>(GetOwner()))
        {
            if (auto* Appearance=Player->FindComponentByClass<UCharacterAppearanceComponent>())
                Appearance->SetDownedPose(true);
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
    ItemFoley::Use(this,"Medkit");
    return true;
}

bool UExpeditionLoadoutComponent::PackProvision(UAshFarmInventorySubsystem* Stock,FName ResourceId)
{
    if (!Stock || !CanAct() || GetCarryQuantity(ResourceId)>=999 ||
        !FCitySupplyInfo::FindFood(ResourceId)) return false;
    if (Stock->RemoveResource(ResourceId,1)!=1) return false;
    ++Carry.FindOrAdd(ResourceId);
    ItemFoley::Pick(this,ResourceId);
    return true;
}

bool UExpeditionLoadoutComponent::CanConsumeProvision(FName ResourceId) const
{
    if (!CanAct() || IsReloading() || GetCarryQuantity(ResourceId) <= 0) return false;
    // Inventory clicks protect full gauges. Using a portion explicitly held in hand is deliberate.
    return FCitySupplyInfo::FindFood(ResourceId) && (ResourceId=="Water"?Thirst:Hunger)<=99.;
}

bool UExpeditionLoadoutComponent::RestoreNeed(FName ResourceId)
{
    const auto* Food=FCitySupplyInfo::FindFood(ResourceId);
    if (!Food) return false;
    const bool Drink=ResourceId=="Water";
    double& Reserve=Drink?Thirst:Hunger;
    Reserve=FMath::Min(100.,Reserve+Food->Restore);
    if (Reserve>CriticalNeed) (Drink?ThirstDamageTime:HungerDamageTime)=0.f;
    LastConsumed=ResourceId;
    ++ConsumedSerial;
    ItemFoley::Use(this,ResourceId);
    return true;
}

bool UExpeditionLoadoutComponent::ConsumeProvision(FName ResourceId)
{
    if (!CanConsumeProvision(ResourceId) || !RestoreNeed(ResourceId)) return false;
    if (--Carry.FindChecked(ResourceId)==0) Carry.Remove(ResourceId);
    return true;
}

bool UExpeditionLoadoutComponent::SpendBottle()
{
    if (!CanAct() || Carry.FindRef("Water")<=0) return false;
    if (--Carry.FindChecked("Water")==0) Carry.Remove("Water");
    return true;
}

bool UExpeditionLoadoutComponent::UseMedkit()
{
    if (!CanAct() || Medkits == 0 || Health >= 100.f || IsReloading()) return false;
    --Medkits;
    ItemFoley::Use(this,"Medkit");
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
        if (auto* Appearance=Player->FindComponentByClass<UCharacterAppearanceComponent>())
            Appearance->SetDownedPose(false);
        auto* Movement = Player->GetCharacterMovement();
        Movement->StopMovementImmediately();
        Movement->SetMovementMode(MOVE_Walking);
    }
    if (auto* Controller = Pawn->GetController()) Controller->SetControlRotation(Rotation);
    UE_LOG(LogTemp, Display, TEXT("Field extraction requested %s, arrived %s"), *RecoveryPoint.GetLocation().ToString(), *Pawn->GetActorLocation().ToString());
    // Restock only after placement succeeds. The carry limits include loaded rounds.
    RifleRounds = Expedition::MagazineSize;
    RifleStock = Expedition::MaxCartridges - RifleRounds;
    Rockets = Expedition::LauncherCapacity;
    RocketStock = Expedition::MaxRockets - Rockets;
    PistolRounds = Expedition::PistolCapacity;
    PistolStock = Expedition::MaxPistolRounds - PistolRounds;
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
    RecoveryFade = 1.f;
    PlayerAudio.Reset();
    UAshFarmFoley::Play(this,"Recover",.41f);
    SetWeaponHidden(bWeaponHidden);
}

int32 UExpeditionLoadoutComponent::Loot(FName ResourceId, int32 Quantity)
{
    if (ResourceId.IsNone() || Quantity <= 0 || !CanAct()) return 0;
    if (ResourceId == TEXT("Weapon_Rifle") || ResourceId == TEXT("Weapon_Launcher") ||
        ResourceId == TEXT("Weapon_Laser") || ResourceId == TEXT("Weapon_DesertEagle"))
    {
        // Guns are permanent equipment. A resupply never changes either slot.
        return 0;
    }
    if (ResourceId == TEXT("Ammo_556"))
    {
        const int32 Added = Expedition::Collect(RifleStock, Quantity, Expedition::MaxCartridges - RifleRounds);
        if (RifleRounds == 0 && !IsReloading()) Expedition::Fill(RifleRounds, RifleStock, Expedition::MagazineSize);
        return Added;
    }
    if (ResourceId == TEXT("Ammo_50AE"))
    {
        const int32 Added = Expedition::Collect(PistolStock, Quantity, Expedition::MaxPistolRounds - PistolRounds);
        if (PistolRounds == 0 && !IsReloading()) Expedition::Fill(PistolRounds, PistolStock, Expedition::PistolCapacity);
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
    if (ResourceId=="Materials")
    {
        auto* GI=GetWorld()->GetGameInstance();
        auto* Stock=GI?GI->GetSubsystem<UAshFarmInventorySubsystem>():nullptr;
        return Stock?Stock->AddResource(ResourceId,Quantity):0;
    }
    return Expedition::Collect(Carry.FindOrAdd(ResourceId), Quantity, 999);
}

int32 UExpeditionLoadoutComponent::Deposit(UAshFarmInventorySubsystem* Inventory,FName ResourceId)
{
    if (!Inventory || ResourceId.IsNone() || ResourceId==TEXT("Weapon_Rifle") || ResourceId==TEXT("Ammo_556")) return 0;
    const int32 Held=Carry.FindRef(ResourceId);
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
    for (FName Id:Snapshot)
    {
        const int32 Moved=Deposit(Inventory,Id);
        if (Moved>0 && !Accepted) ItemFoley::Pick(this,Id,.5f);
        Accepted+=Moved;
    }
    return Accepted;
}

int32 UExpeditionLoadoutComponent::GetCarryQuantity(FName ResourceId) const
{
    if (ResourceId=="Ammo_556") return GetAmmo();
    if (ResourceId=="Ammo_50AE") return PistolRounds+PistolStock;
    if (ResourceId=="Ammo_Rocket") return Rockets+RocketStock;
    if (ResourceId=="Medkit") return Medkits;
    if (ResourceId=="Materials")
    {
        auto* GI=GetWorld()->GetGameInstance();
        auto* Stock=GI?GI->GetSubsystem<UAshFarmInventorySubsystem>():nullptr;
        return Stock?Stock->GetQuantity(ResourceId):0;
    }
    return Carry.FindRef(ResourceId);
}
