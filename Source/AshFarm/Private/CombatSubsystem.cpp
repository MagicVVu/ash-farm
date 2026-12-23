#include "CombatSubsystem.h"
#include "CitySupplies.h"
#include "AshFarmInventorySubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ExpeditionCache.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

void UCombatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    // Main game mode calls RegisterCombatResources/InstallMainCaches after inventory init.

}

void UCombatSubsystem::RegisterCombatResources()
{
    if (UGameInstance* Instance=GetWorld()?GetWorld()->GetGameInstance():nullptr)
    {
        auto* Inventory=Instance->GetSubsystem<UAshFarmInventorySubsystem>();
        if (!Inventory) return;
        // Water is already a farm resource. Food travels in the same pack
        // and gets its own labels when the player returns it to the warehouse.
        for (int32 I=1;I<FCitySupplyInfo::Rations;++I)
        {
            const auto& Food=FCitySupplyInfo::Get(ECitySupply(I));
            Inventory->RegisterResource({Food.Id,TEXT("Food"),FText::FromString(Food.Label)});
        }
        for (const auto& Pair:TArray<FAshFarmResourceDefinition>{
            {TEXT("Ammo_556"),TEXT("Combat"),FText::FromString(TEXT("5.56 mm rounds"))},
            {TEXT("Ammo_50AE"),TEXT("Combat"),FText::FromString(TEXT(".50 AE rounds"))},
            {TEXT("Ammo_Rocket"),TEXT("Combat"),FText::FromString(TEXT("Rockets"))},
            {TEXT("Medkit"),TEXT("Combat"),FText::FromString(TEXT("Medkit"))},
            {TEXT("Maw_Trophy"),TEXT("Combat"),FText::FromString(TEXT("Riftjaw trophy"))},
            {TEXT("Weapon_Launcher"),TEXT("Combat"),FText::FromString(TEXT("Rocket launcher"))},
            {TEXT("Weapon_Laser"),TEXT("Combat"),FText::FromString(TEXT("Laser cannon"))},
            {TEXT("Weapon_DesertEagle"),TEXT("Combat"),FText::FromString(TEXT("Desert Eagle"))},
            {TEXT("Weapon_Rifle"),TEXT("Combat"),FText::FromString(TEXT("Carbine"))}})
            Inventory->RegisterResource(Pair);
    }
}

void UCombatSubsystem::InstallMainCaches()
{
    UWorld* World=GetWorld();
    if (!World || UGameplayStatics::GetCurrentLevelName(World,true)!=TEXT("Main")) return;
    TSet<FName> Existing;
    for (TActorIterator<AExpeditionCache> It(World); It; ++It) Existing.Add(It->CacheId);
    auto Spawn=[World,&Existing](FName Id,FVector Location,const TArray<FCombatLootEntry>& Entries, float Restock=0.f)
    {
        if (Existing.Contains(Id)) return;
        auto* Cache=World->SpawnActor<AExpeditionCache>(Location,FRotator::ZeroRotator);
        if (!Cache) return;
        Cache->Configure(Id,Entries,Restock);
#if WITH_EDITOR
        Cache->SetActorLabel(TEXT("CombatCache_")+Id.ToString());
        Cache->SetFolderPath(TEXT("Expedition/Cache"));
#endif
    };
    const auto Loot=[](FName Id,FName Category,int32 Quantity,ECombatLootKind Kind,const TCHAR* Label)
    {
        FCombatLootEntry Entry; Entry.ResourceId=Id; Entry.Category=Category;
        Entry.Quantity=Quantity; Entry.Kind=Kind; Entry.DisplayName=FText::FromString(Label); return Entry;
    };
    // A reusable field locker east of the pump, clear of the main pedestrian axis.
    Spawn(TEXT("FarmArmory"),FVector(900,385,3),{
        Loot(TEXT("Weapon_DesertEagle"),TEXT("Combat"),1,ECombatLootKind::Weapon,TEXT("Desert Eagle")),
        Loot(TEXT("Weapon_Laser"),TEXT("Combat"),1,ECombatLootKind::Weapon,TEXT("Laser cannon")),
        Loot(TEXT("Weapon_Launcher"),TEXT("Combat"),1,ECombatLootKind::Weapon,TEXT("Rocket launcher")),
        Loot(TEXT("Weapon_Rifle"),TEXT("Combat"),1,ECombatLootKind::Weapon,TEXT("Carbine")),
        Loot(TEXT("Ammo_556"),TEXT("Combat"),60,ECombatLootKind::Ammunition,TEXT("Rounds")),
        Loot(TEXT("Ammo_50AE"),TEXT("Combat"),14,ECombatLootKind::Ammunition,TEXT(".50 AE")),
        Loot(TEXT("Ammo_Rocket"),TEXT("Combat"),4,ECombatLootKind::Ammunition,TEXT("Rockets")),
        Loot(TEXT("Medkit"),TEXT("Combat"),2,ECombatLootKind::Supply,TEXT("Medkits"))},60.f);
    // A side alcove beside the surveyed west cargo lane, clear of the capsule path.
    FVector West(-301,-4080,-8);
    // The converted southern causeway carries the player toward the 04 BASIN gate.
    FVector Basin(-18000,5100,0);
    Spawn(TEXT("CityWestSupply"),West,{
        Loot(TEXT("Weapon_Rifle"),TEXT("Combat"),1,ECombatLootKind::Weapon,TEXT("Carbine")),
        Loot(TEXT("Ammo_556"),TEXT("Combat"),30,ECombatLootKind::Ammunition,TEXT("Rounds")),
        Loot(TEXT("Ammo_50AE"),TEXT("Combat"),7,ECombatLootKind::Ammunition,TEXT(".50 AE")),
        Loot(TEXT("Water"),TEXT("Water"),5,ECombatLootKind::Supply,TEXT("Water")),
        Loot(TEXT("Materials"),TEXT("Material"),4,ECombatLootKind::Supply,TEXT("Building materials")),
        Loot(TEXT("Seed_Carrot"),TEXT("Seed"),2,ECombatLootKind::Supply,TEXT("Carrot seeds"))});
    Spawn(TEXT("BasinApproachSupply"),Basin,{
        Loot(TEXT("Ammo_556"),TEXT("Combat"),15,ECombatLootKind::Ammunition,TEXT("Rounds")),
        Loot(TEXT("Ammo_50AE"),TEXT("Combat"),7,ECombatLootKind::Ammunition,TEXT(".50 AE")),
        Loot(TEXT("Ammo_Rocket"),TEXT("Combat"),2,ECombatLootKind::Ammunition,TEXT("Rockets")),
        Loot(TEXT("Medkit"),TEXT("Combat"),1,ECombatLootKind::Supply,TEXT("Medkit")),
        Loot(TEXT("Materials"),TEXT("Material"),5,ECombatLootKind::Supply,TEXT("Building materials")),
        Loot(TEXT("Water"),TEXT("Water"),3,ECombatLootKind::Supply,TEXT("Water"))});
}

void UCombatSubsystem::RegisterMonsterTrophy(int32 ClanId,FVector Location)
{
    if (!GetWorld()) return;
    auto* Cache=GetWorld()->SpawnActor<AExpeditionCache>(Location+FVector(0,0,24),FRotator::ZeroRotator);
    if (!Cache) return;
    FCombatLootEntry Trophy;
    Trophy.ResourceId=TEXT("Maw_Trophy");
    Trophy.Category=TEXT("Combat");
    Trophy.Quantity=1;
    Trophy.Kind=ECombatLootKind::Trophy;
    Trophy.DisplayName=FText::FromString(TEXT("Riftjaw trophy"));
    Cache->Configure(FName(*FString::Printf(TEXT("MawTrophy_%d"),ClanId)),{Trophy});
#if WITH_EDITOR
    Cache->SetActorLabel(FString::Printf(TEXT("Maw_Trophy_%d"),ClanId));
    Cache->SetFolderPath(TEXT("Expedition/Trophies"));
#endif
}
