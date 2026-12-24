#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AshFarmInventorySubsystem.h"
#include "BasinEcology.h"
#include "CitySupplies.h"
#include "CombatTypes.h"
#include "CityInfected.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "ExpeditionCache.h"
#include "ExpeditionLoadout.h"
#include "FarmPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDefinitions,
    "AshFarm.Combat.ResourceDefinitions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCombatDefinitions::RunTest(const FString& Parameters)
{
    FAshFarmResourceDefinition Ammo;
    Ammo.ResourceId=TEXT("Ammo_556");
    Ammo.Category=TEXT("Combat");
    Ammo.DisplayName=FText::FromString(TEXT("5.56 mm rounds"));
    TestTrue(TEXT("Combat ammo definition has an ID"),!Ammo.ResourceId.IsNone());
    TestEqual(TEXT("Combat ammo category is stable"),Ammo.Category,FName(TEXT("Combat")));

    FCombatLootEntry Rifle;
    Rifle.ResourceId=TEXT("Weapon_Rifle");
    Rifle.Kind=ECombatLootKind::Weapon;
    Rifle.Quantity=1;
    TestEqual(TEXT("Rifle cache entry is one pickup"),Rifle.Quantity,1);
    TestEqual(TEXT("Rifle cache entry has weapon kind"),Rifle.Kind,ECombatLootKind::Weapon);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatMawBehaviour,
    "AshFarm.Combat.MawWarningAndDamageWindow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCombatMawBehaviour::RunTest(const FString& Parameters)
{
    Basin::FBehaviour Maw;
    Maw.Species=TEXT("Maw");
    Basin::FSenses Seen;
    Seen.VisitorRange=500.f;
    Seen.TargetMark=300.f;
    Maw.Patrol(Seen,.1f,850.f,1200.f);
    TestEqual(TEXT("Maw warns before rushing"),Maw.Action,FName(TEXT("Challenge")));
    const float WarningMove=Maw.Patrol(Seen,1.5f,850.f,1200.f);
    TestEqual(TEXT("Warning phase holds position"),WarningMove,0.f);
    const float Rush=Maw.Patrol(Seen,.4f,850.f,1200.f);
    TestTrue(TEXT("Maw rushes only after warning"),Rush<0.f);
    TestEqual(TEXT("Rush state is explicit"),Maw.Action,FName(TEXT("Rush")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmRocketBlastTest,
    "AshFarm.Combat.RocketBlast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmRocketBlastTest::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* World = Fixture.GetTestWorld();
    auto* Body = World->SpawnActor<ACharacter>(FVector(0,0,100),FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    if (!Body || !PC || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Body);
    PC->SetViewTarget(Body);
    auto* Kit = PC->GetExpeditionLoadout();
    if (!Kit || !Kit->Equip(EFieldWeapon::Launcher)) return false;
    auto Tick = [Kit](float Dt) { Kit->TickComponent(Dt,LEVELTICK_All,&Kit->PrimaryComponentTick); };
    FVector Eye;
    FRotator Aim;
    PC->GetPlayerViewPoint(Eye,Aim);
    const auto Point = [&](double X, double Y)
    {
        return Body->GetPawnViewLocation()+Aim.RotateVector(FVector(X,Y,0));
    };
    auto* Wall = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->InitBoxExtent(FVector(4,900,900));
    Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Box->SetWorldLocationAndRotation(Point(300,0),Aim);
    Box->RegisterComponent();
    FRandomStream Random(32);
    const auto Spawn = [&](double X, double Y)
    {
        auto* Target = World->SpawnActor<ACityInfected>(Point(X,Y)-FVector(0,0,100),FRotator::ZeroRotator);
        Target->bRaider=true;
        Target->Configure(3,Random);
        return Target;
    };
    auto* Near = Spawn(220,120);
    auto* Far = Spawn(220,-355);
    auto* Behind = Spawn(390,110);
    auto* Outside = Spawn(230,570);
    TestTrue(TEXT("Fire into thin cover"),Kit->Fire());
    Tick(.1f);
    TestFalse(TEXT("Cover detonates the projectile"),Kit->HasRocketInFlight());
    TestTrue(TEXT("Shooter injured"),Kit->GetHealth()>0.f && Kit->GetHealth()<100.f);
    TestTrue(TEXT("Multiple creatures hit with falloff"),Near->GetHealth()<Far->GetHealth() && Far->GetHealth()<Far->GetMaxHealth());
    TestEqual(TEXT("No splash through cover"),Behind->GetHealth(),Behind->GetMaxHealth());
    TestEqual(TEXT("Outside blast radius"),Outside->GetHealth(),Outside->GetMaxHealth());
    const float Injured=Kit->GetHealth(), Once=Near->GetHealth();
    TestTrue(TEXT("Reload after splash"),Kit->Reload());
    Tick(2.3f);
    TestTrue(TEXT("No repeated damage during visual trails"),Kit->GetHealth()==Injured && Near->GetHealth()==Once);
    Box->SetWorldLocation(Point(780,0));
    auto* Direct = Spawn(610,0);
    TestTrue(TEXT("Second rocket"),Kit->Fire());
    Tick(.2f);
    TestEqual(TEXT("Direct strike is not also a splash"),Direct->GetHealth(),Direct->GetMaxHealth()-200.f);
    TestEqual(TEXT("Shooter safe at distance"),Kit->GetHealth(),Injured);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExpeditionFieldKit,
    "AshFarm.Combat.FieldKit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FExpeditionFieldKit::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    UWorld* World = Fixture.GetTestWorld();
    const FVector Start(0,0,100);
    auto* Visitor = World->SpawnActor<ACharacter>(Start, FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    if (!Visitor || !PC || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Visitor);
    PC->SetViewTarget(Visitor);
    auto* Kit = PC->GetExpeditionLoadout();
    if (!TestNotNull(TEXT("Loadout installed at possession"), Kit)) return false;
    auto Advance = [Kit](float Seconds)
    {
        Kit->TickComponent(Seconds, LEVELTICK_All, &Kit->PrimaryComponentTick);
    };

    TestTrue(TEXT("All weapons available before looting"), Kit->Owns(EFieldWeapon::Knife) && Kit->HasRifle()
        && Kit->Owns(EFieldWeapon::Launcher) && Kit->Owns(EFieldWeapon::Laser) && Kit->Owns(EFieldWeapon::DesertEagle));
    TestEqual(TEXT("Carbine in A"), Kit->GetSlotWeapon(0), EFieldWeapon::Rifle);
    TestEqual(TEXT("Launcher in B"), Kit->GetSlotWeapon(1), EFieldWeapon::Launcher);
    TestTrue(TEXT("Start with empty hands"),Kit->IsHolstered() && !Kit->Fire());
    TestTrue(TEXT("A draws loaded carbine"), Kit->PressSlot(0) && Kit->GetWeapon()==EFieldWeapon::Rifle
        && Kit->GetMagazine()==30 && Kit->GetReserve()==60);
    TestTrue(TEXT("B switches to loaded launcher"), Kit->PressSlot(1) && Kit->GetWeapon()==EFieldWeapon::Launcher
        && Kit->GetMagazine()==1 && Kit->GetReserve()==4);
    TestTrue(TEXT("B holsters launcher"), Kit->PressSlot(1) && Kit->IsHolstered());
    TestTrue(TEXT("Draw knife before visiting armory"), Kit->AssignSlot(0,EFieldWeapon::Knife)
        && Kit->PressSlot(0) && Kit->GetWeapon()==EFieldWeapon::Knife);
    TestTrue(TEXT("Swing"), Kit->Fire());
    TestFalse(TEXT("No repeated damage within a single swing"), Kit->Fire());
    Advance(.5f);
    auto* Cache = World->SpawnActor<AExpeditionCache>(FVector(-250,0,0), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Field locker"), Cache)) return false;
    auto Entry = [](FName Id, int32 Count, ECombatLootKind Kind)
    {
        FCombatLootEntry Value;
        Value.ResourceId = Id;
        Value.Quantity = Count;
        Value.Kind = Kind;
        return Value;
    };
    Cache->Configure(TEXT("TestLocker"), {
        Entry(TEXT("Weapon_DesertEagle"),1,ECombatLootKind::Weapon),
        Entry(TEXT("Weapon_Laser"),1,ECombatLootKind::Weapon),
        Entry(TEXT("Weapon_Launcher"),1,ECombatLootKind::Weapon),
        Entry(TEXT("Weapon_Rifle"),1,ECombatLootKind::Weapon),
        Entry(TEXT("Ammo_556"),60,ECombatLootKind::Ammunition),
        Entry(TEXT("Ammo_50AE"),14,ECombatLootKind::Ammunition),
        Entry(TEXT("Ammo_Rocket"),4,ECombatLootKind::Ammunition)}, 60.f);
    IFarmInteractable::Execute_OnFarmInteracted(Cache,PC);
    IFarmInteractable::Execute_OnFarmInteracted(Cache,PC);
    TestTrue(TEXT("Pickup survives during cooldown"), !Cache->bCollected && Cache->RestockRemaining()>0.f);
    TestEqual(TEXT("One grant of rounds per cooldown"), Kit->GetAmmo(), 150);
    TestEqual(TEXT("One grant of .50 AE per cooldown"), Kit->GetCarryQuantity(TEXT("Ammo_50AE")), 42);
    TestEqual(TEXT("One grant of rockets per cooldown"), Kit->GetCarryQuantity(TEXT("Ammo_Rocket")), 9);
    TestTrue(TEXT("Duplicate weapons preserve slots"), Kit->GetSlotWeapon(0)==EFieldWeapon::Knife
        && Kit->GetSlotWeapon(1)==EFieldWeapon::Launcher);
    TestTrue(TEXT("Assign carbine to B"), Kit->AssignSlot(1,EFieldWeapon::Rifle));
    TestTrue(TEXT("Draw second slot"),Kit->PressSlot(1));
    TestEqual(TEXT("Carbine ready"), Kit->GetWeapon(), EFieldWeapon::Rifle);
    TestTrue(TEXT("Single round"), Kit->Fire());
    TestTrue(TEXT("Partial reload"), Kit->Reload());
    Advance(.7f);
    TestTrue(TEXT("Mid-reload"), Kit->GetReloadProgress()>.4f && Kit->GetReloadProgress()<.6f);
    TestEqual(TEXT("Ballistic service tracks reload"), Kit->GetServiceProgress(), Kit->GetReloadProgress());
    TestFalse(TEXT("No shots while reloading"), Kit->Fire());
    Kit->Cycle(-1);
    TestFalse(TEXT("Switch cancels reload"), Kit->IsReloading());
    Kit->Cycle(1);
    TestEqual(TEXT("Cancellation preserves magazine"), Kit->GetMagazine(), 29);
    TestTrue(TEXT("Restart reload"), Kit->Reload());
    Advance(1.5f);
    TestTrue(TEXT("Completed reload conserves rounds"), Kit->GetMagazine()==30 && Kit->GetReserve()==119);
    TestEqual(TEXT("Bounded ammo pickups"), Kit->Loot(TEXT("Ammo_556"),999), 151);
    TestEqual(TEXT("Pack reports loaded and spare rounds"), Kit->GetCarryQuantity(TEXT("Ammo_556")), 300);

    Kit->Equip(EFieldWeapon::Laser);
    TestFalse(TEXT("Cold laser cannot vent"), Kit->Reload());
    for (int32 I=0; I<12; ++I)
    {
        TestTrue(TEXT("Beam pulse"), Kit->Fire());
        Advance(.1f);
    }
    TestTrue(TEXT("Laser latches at peak heat"), Kit->IsOverheated());
    TestFalse(TEXT("Overheat blocks fire"), Kit->Fire());
    TestFalse(TEXT("Manual vent cannot shorten thermal lock"), Kit->Reload());
    const float LockStart = Kit->GetServiceProgress();
    TestTrue(TEXT("Automatic vent starts during thermal lock"), LockStart>0.f && !Kit->IsReloading());
    Advance(1.f);
    TestTrue(TEXT("Automatic vent advances"), Kit->GetServiceProgress()>LockStart && Kit->IsOverheated());
    TestTrue(TEXT("Switch weapon during thermal lock"), Kit->Equip(EFieldWeapon::Rifle));
    TestEqual(TEXT("Stowed laser cannot animate rifle"), Kit->GetServiceProgress(),0.f);
    TestTrue(TEXT("Switching back resumes auto vent"), Kit->Equip(EFieldWeapon::Laser)
        && Kit->GetServiceProgress()>LockStart && !Kit->Reload());
    Advance(3.f);
    TestFalse(TEXT("Cools while idle"), Kit->IsOverheated());
    TestEqual(TEXT("Automatic vent cleared"), Kit->GetServiceProgress(),0.f);
    TestEqual(TEXT("Beam draws no ballistic ammunition"), Kit->GetAmmo(), 300);
    TestEqual(TEXT("Only successful attacks increment serial"), Kit->GetShotSerial(), 14);

    TestTrue(TEXT("Manual laser vent"), Kit->Fire() && Kit->Reload());
    Advance(.5f);
    TestTrue(TEXT("Venting blocks firing and repeated requests"), Kit->IsReloading()
        && Kit->GetServiceProgress()>.4f && Kit->GetServiceProgress()<.6f && !Kit->Fire() && !Kit->Reload());
    TestTrue(TEXT("Switching cancels vent without resetting heat"), Kit->Equip(EFieldWeapon::Rifle)
        && !Kit->IsReloading() && Kit->GetHeat()>0.f);
    TestTrue(TEXT("Restart manual vent"), Kit->Equip(EFieldWeapon::Laser) && Kit->Reload());
    Advance(1.1f);
    TestTrue(TEXT("Venting clears heat and consumes no cartridges"), !Kit->IsReloading()
        && Kit->GetHeat()==0.f && Kit->GetServiceProgress()==0.f && Kit->GetAmmo()==300);

    TestTrue(TEXT("Select Desert Eagle from the pack"), Kit->AssignSlot(1,EFieldWeapon::DesertEagle)
        && Kit->PressSlot(1) && Kit->GetWeaponName()==TEXT("Desert Eagle"));
    TestTrue(TEXT("Pistol starts loaded"), Kit->GetCapacity()==7 && Kit->GetMagazine()==7 && Kit->GetReserve()==35);
    const int32 BeforePistol=Kit->GetShotSerial();
    for (int32 I=0; I<7; ++I)
    {
        TestTrue(TEXT("Fire pistol"), Kit->Fire());
        TestFalse(TEXT("Pistol blocks second shot during recovery"), Kit->Fire());
        Advance(.33f);
    }
    TestTrue(TEXT("Empty trigger starts a reload"), !Kit->Fire() && Kit->IsReloading());
    TestEqual(TEXT("Only live rounds trigger feedback"), Kit->GetShotSerial(), BeforePistol+7);
    TestEqual(TEXT("No rifle ammunition spent by pistol"), Kit->GetAmmo(), 300);
    Advance(.55f);
    TestTrue(TEXT("Pistol holster interrupts reload"), Kit->PressSlot(1) && Kit->IsHolstered() && !Kit->IsReloading());
    TestTrue(TEXT("Draw and manually reload pistol"), Kit->PressSlot(1) && Kit->GetMagazine()==0 && Kit->Reload());
    Advance(1.2f);
    TestTrue(TEXT("Reload preserves .50 AE total"), Kit->GetMagazine()==7 && Kit->GetReserve()==28);
    TestEqual(TEXT("Pistol carry limit includes magazine"), Kit->Loot(TEXT("Ammo_50AE"),999), 35);
    TestTrue(TEXT("Spend one before extraction"), Kit->Fire());
    Advance(.33f);

    // Perpendicular to the actual camera, including the test world's default view.
    FVector Eye;
    FRotator Aim;
    PC->GetPlayerViewPoint(Eye,Aim);
    auto* Wall = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->InitBoxExtent(FVector(4,1000,1000));
    Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Box->SetWorldLocationAndRotation(Visitor->GetPawnViewLocation()+Aim.Vector()*650.,Aim);
    Box->RegisterComponent();
    Kit->Equip(EFieldWeapon::Launcher);
    TestTrue(TEXT("Launch"), Kit->Fire());
    TestTrue(TEXT("Flight is asynchronous"), Kit->HasRocketInFlight());
    Advance(.01f);
    TestTrue(TEXT("Still flying"), Kit->HasRocketInFlight());
    Advance(.35f);
    TestFalse(TEXT("Sweep catches thin cover"), Kit->HasRocketInFlight());
    TestTrue(TEXT("One rocket consumed"), Kit->GetMagazine()==0 && Kit->GetReserve()==8);
    TestTrue(TEXT("Load next rocket"), Kit->Reload());

    TestEqual(TEXT("Five starting medkits"), Kit->GetMedkits(),5);
    TestFalse(TEXT("No waste at full health"), Kit->UseMedkit());
    TestTrue(TEXT("Take damage"), Kit->TakeHit(65.f));
    TestEqual(TEXT("Visible injury"), Kit->GetDamageFlash(),1.f);
    Advance(.2f);
    const float Flash=Kit->GetDamageFlash();
    TestTrue(TEXT("Flash fades"), Flash>0.f && Flash<1.f);
    TestFalse(TEXT("Protected immediately after a hit"), Kit->TakeHit(1.f));
    TestEqual(TEXT("Blocked hit cannot restart flash"), Kit->GetDamageFlash(),Flash);
    TestFalse(TEXT("No healing mid-reload"), Kit->UseMedkit());
    Advance(2.3f);
    TestTrue(TEXT("Consume one medkit"), Kit->UseMedkit());
    TestTrue(TEXT("Partial heal"), Kit->GetMedkits()==4 && Kit->GetHealth()==75.f);
    TestEqual(TEXT("Flash cleared"), Kit->GetDamageFlash(),0.f);
    const int32 InitialMaterials = Kit->GetCarryQuantity(TEXT("Materials"));
    TestEqual(TEXT("Carry building materials"), Kit->Loot(TEXT("Materials"),7),7);
    TestTrue(TEXT("Spend a round before recovery"), Kit->Equip(EFieldWeapon::Rifle) && Kit->Fire());
    Advance(.13f);
    TestTrue(TEXT("Launch before knockdown"), Kit->Equip(EFieldWeapon::Launcher) && Kit->Fire());
    TestTrue(TEXT("Begin launcher reload"), Kit->Reload());
    const int32 ShotsBeforeDeath = Kit->GetShotSerial();
    Visitor->SetActorLocation(Start+FVector(240,0,0));
    TestTrue(TEXT("Lethal hit"), Kit->TakeHit(100.f));
    TestTrue(TEXT("Zero HP is a timed state"), Kit->IsDowned() && Kit->GetDownedRemaining()==4.f);
    TestFalse(TEXT("Knockdown cancels reload"), Kit->IsReloading());
    TestFalse(TEXT("Knockdown clears the old projectile"), Kit->HasRocketInFlight());
    TestFalse(TEXT("Cannot fire while down"), Kit->Fire());
    TestFalse(TEXT("Cannot heal while down"), Kit->UseMedkit());
    Advance(3.f);
    TestTrue(TEXT("No restock during extraction"), Kit->IsDowned() && Kit->GetAmmo()==299
        && Kit->GetMagazine()==0 && Kit->GetReserve()==7);
    Advance(1.1f);
    TestTrue(TEXT("Recover at original spawn"), Visitor->GetActorLocation().Equals(Start, 1.) && Kit->GetHealth()==100.f);
    TestTrue(TEXT("Walking restored"), Visitor->GetCharacterMovement()->IsMovingOnGround());
    TestFalse(TEXT("Protected after recovery"), Kit->TakeHit(75.f));
    TestEqual(TEXT("Selection retained"), Kit->GetWeapon(), EFieldWeapon::Launcher);
    TestEqual(TEXT("No simulated shot at spawn"), Kit->GetShotSerial(), ShotsBeforeDeath);
    TestTrue(TEXT("Launcher fully supplied"), Kit->GetMagazine()==1 && Kit->GetReserve()==9);
    TestEqual(TEXT("Stowed Desert Eagle fully supplied"), Kit->GetCarryQuantity(TEXT("Ammo_50AE")), 70);
    TestEqual(TEXT("No surplus rockets"), Kit->Loot(TEXT("Ammo_Rocket"),1),0);
    TestEqual(TEXT("No free medkits"), Kit->GetMedkits(),4);
    TestEqual(TEXT("Leave overflow at the pickup"), Kit->Loot(TEXT("Medkit"),7),5);
    TestEqual(TEXT("Medkit pouch capacity"), Kit->GetMedkits(),9);
    TestEqual(TEXT("Cargo preserved"), Kit->GetCarryQuantity(TEXT("Materials")),InitialMaterials+7);
    TestTrue(TEXT("Armory cooldown retained"), Cache->RestockRemaining()>0.f);
    TestTrue(TEXT("Stowed rifle fully supplied"), Kit->Equip(EFieldWeapon::Rifle)
        && Kit->GetMagazine()==30 && Kit->GetReserve()==270);
    TestEqual(TEXT("No surplus rounds"), Kit->Loot(TEXT("Ammo_556"),1),0);
    TestTrue(TEXT("Ready to fire on return"), Kit->Fire());
    TestEqual(TEXT("Restock happens only once"), Kit->GetAmmo(),299);
    Advance(3.1f);
    TestEqual(TEXT("Vision fully restored"), Kit->GetRecoveryFade(),0.f);
    TestEqual(TEXT("Ordinary ticks preserve spent round"), Kit->GetAmmo(),299);
    TestTrue(TEXT("Laser still owned"), Kit->Equip(EFieldWeapon::Laser));
    for (int32 I=0; I<12; ++I)
    {
        TestTrue(TEXT("Heat laser before extraction"), Kit->Fire());
        Advance(.1f);
    }
    TestTrue(TEXT("Downed while overheated"), Kit->IsOverheated() && Kit->TakeHit(100.f));
    Advance(4.1f);
    TestTrue(TEXT("Laser restored and selected"), Kit->GetWeapon()==EFieldWeapon::Laser
        && !Kit->IsOverheated() && Kit->GetHeat()==0.f && Kit->Fire());
    TestEqual(TEXT("Second recovery replenishes stowed rifle again"), Kit->GetAmmo(),300);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExpeditionStarterRecovery,
    "AshFarm.Combat.StarterRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FExpeditionStarterRecovery::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* World = Fixture.GetTestWorld();
    auto* Visitor = World->SpawnActor<ACharacter>(FVector(0,0,100), FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    if (!Visitor || !PC || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Visitor);
    auto* Kit = PC->GetExpeditionLoadout();
    if (!TestNotNull(TEXT("Loadout installed"), Kit)) return false;
    TestEqual(TEXT("Collect rounds before armory visit"), Kit->Loot(TEXT("Ammo_556"),7),7);
    TestEqual(TEXT("Rounds added to starting supply"), Kit->GetAmmo(),97);
    TestTrue(TEXT("Swap starter slots"), Kit->AssignSlot(0,EFieldWeapon::Launcher));
    TestTrue(TEXT("Knockdown before armory visit"), Kit->TakeHit(100.f));
    Kit->TickComponent(4.1f, LEVELTICK_All, &Kit->PrimaryComponentTick);
    TestTrue(TEXT("Recovered with empty hands"), !Kit->IsDowned() && Kit->IsHolstered());
    TestEqual(TEXT("Starter rifle replenished"), Kit->GetAmmo(),300);
    TestEqual(TEXT("Duplicate launcher ignored"), Kit->Loot(TEXT("Weapon_Launcher"),1),0);
    TestTrue(TEXT("Slot swap survives recovery and duplicate pickup"),
        Kit->GetSlotWeapon(0)==EFieldWeapon::Launcher && Kit->GetSlotWeapon(1)==EFieldWeapon::Rifle);
    TestTrue(TEXT("Starter launcher replenished"), Kit->PressSlot(0) && Kit->GetWeapon()==EFieldWeapon::Launcher
        && Kit->GetMagazine()==1 && Kit->GetReserve()==9);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExpeditionProvisionUse,
    "AshFarm.Combat.ProvisionUse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FExpeditionProvisionUse::RunTest(const FString& Parameters)
{
    FTestWorldWrapper Fixture;
    if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
    auto* World = Fixture.GetTestWorld();
    auto* Visitor = World->SpawnActor<ACharacter>(FVector(0,0,100), FRotator::ZeroRotator);
    auto* PC = World->SpawnActor<AFarmPlayerController>();
    if (!Visitor || !PC || !Fixture.BeginPlayInTestWorld()) return false;
    PC->Possess(Visitor);
    auto* Kit = PC->GetExpeditionLoadout();
    if (!TestNotNull(TEXT("Loadout installed"), Kit)) return false;

    for (int32 I=0; I<FCitySupplyInfo::FoodSlots; ++I)
    {
        const FName Id=FCitySupplyInfo::Food(I).Id;
        TestEqual(*Id.ToString(), Kit->GetCarryQuantity(Id), Id=="Water"?6:2);
    }
    for (const TCHAR* Seed : {TEXT("Seed_Carrot"),TEXT("Seed_Cabbage"),TEXT("Seed_Potato"),
                             TEXT("Seed_Corn"),TEXT("Seed_Beet")})
        TestEqual(Seed, Kit->GetCarryQuantity(Seed), 2);
    TestEqual(TEXT("Demo collection includes one trophy"), Kit->GetCarryQuantity("Maw_Trophy"), 1);
    TestFalse(TEXT("Full gauge prevents drinking from pack"), Kit->ConsumeProvision("Water"));
    TestTrue(TEXT("A bottle can go towards watering"), Kit->SpendBottle());
    TestTrue(TEXT("B stores held portions"), Kit->TakeInHand("Food_Bread",2) && Kit->PressSlot(1));
    TestEqual(TEXT("Collected bread stacks with starting supplies"), Kit->GetCarryQuantity("Food_Bread"), 4);
    TestEqual(TEXT("Neither storage nor watering starts an animation"), Kit->GetConsumedSerial(), 0);
    TestTrue(TEXT("A eats last held apple"), Kit->TakeInHand("Food_Apple",1) && Kit->PressSlot(0));
    TestTrue(TEXT("Consumed ID survives clearing the hand"), Kit->GetHeldItem().IsNone()
        && Kit->GetLastConsumed()=="Food_Apple" && Kit->GetConsumedSerial()==1);
    for (int32 I=0; I<4; ++I) Kit->ExertForClimb(true);
    TestTrue(TEXT("Drink one from pack"), Kit->ConsumeProvision("Water"));
    TestTrue(TEXT("Exactly one drink animation"), Kit->GetLastConsumed()=="Water" && Kit->GetConsumedSerial()==2);
    TestFalse(TEXT("Second drink refused"), Kit->ConsumeProvision("Water"));
    TestEqual(TEXT("Refusal cannot repeat animation"), Kit->GetConsumedSerial(), 2);
    return true;
}

#endif
