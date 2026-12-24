#include "CitySupplies.h"
#include "AshFarmFoley.h"
#include "ItemFoley.h"

#include "CitySupplyArt.h"
#include "CitySupplyStock.h"
#include "SupplyFurniture.h"
#include "GreylineConsole.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "ExpeditionLoadout.h"
#include "FarmGlazing.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"

const FCitySupplyInfo& FCitySupplyInfo::Get(ECitySupply Kind)
{
    static const FCitySupplyInfo Items[]={
        {"Water",         TEXT("Water"),      35},
        {"Food_Crackers", TEXT("Crackers"),   15},
        {"Food_Apple",    TEXT("Apple"),      20},
        {"Food_Bread",    TEXT("Bread"),      30},
        {"Food_Rice",     TEXT("Rice meal"),  40},
        {"Weapon_Rifle",  TEXT("Carbine"),     0},
        {"Ammo_556",      TEXT("5.56 mm"),     0},
        {"Weapon_Laser",  TEXT("Laser cannon"),0},
        {"Medkit",        TEXT("Medkit"),      0},
        {"Seed_Carrot",   TEXT("Carrot seeds"),0},
        {"Seed_Cabbage",  TEXT("Cabbage seeds"),0},
        {"Crop_Carrot",   TEXT("Carrot"),     12},
        {"Crop_Cabbage",  TEXT("Cabbage"),    18},
        {"Crop_Potato",   TEXT("Potato"),     16},
        {"Crop_Corn",     TEXT("Corn"),       15},
        {"Crop_Beet",     TEXT("Beet"),       18},
        {"Weapon_DesertEagle", TEXT("Desert Eagle"), 0},
        {"Weapon_Launcher", TEXT("Rocket launcher"), 0},
        {"Ammo_50AE",     TEXT(".50 AE"),      0},
        {"Ammo_Rocket",   TEXT("Rocket"),      0}
    };
    static_assert(UE_ARRAY_COUNT(Items)==int32(ECitySupply::Rocket)+1);
    return Items[int32(Kind)];
}

static ECitySupply FoodKind(int32 I)
{
    check(I>=0 && I<FCitySupplyInfo::FoodSlots);
    return I<FCitySupplyInfo::Rations ? ECitySupply(I) :
        ECitySupply(int32(ECitySupply::Carrot)+I-FCitySupplyInfo::Rations);
}

const FCitySupplyInfo& FCitySupplyInfo::Food(int32 I)
{
    return Get(FoodKind(I));
}

const FCitySupplyInfo* FCitySupplyInfo::FindFood(FName Id, ECitySupply* OutKind)
{
    for (int32 I=0; I<FoodSlots; ++I)
    {
        const auto& Info=Food(I);
        if (Info.Id!=Id) continue;
        if (OutKind) *OutKind=FoodKind(I);
        return &Info;
    }
    return nullptr;
}

struct FCitySupplyScene
{
    struct FSpot
    {
        FTransform Pose;
        ECitySupply Kind;
        int32 Count;
        bool Case;
        TWeakObjectPtr<AActor> Floor;
        FStorageFront Front;
    };
    struct FDisplay
    {
        TWeakObjectPtr<AActor> Item,Stand;
        FVector Half=FVector::ZeroVector;
        FCitySupplyStock Stock{};
        bool Wanted=false;
        TUniquePtr<FStorageMotion> Storage;
    };
    // The closed position is a stable key even while the item is moving.
    // Only opened compartments and changed quantities need per-world state.
    TMap<FIntVector,FCitySupplyStock> Remaining;
    double NextRefill=TNumericLimits<double>::Max();
    TSet<FIntVector> Opened;
    TMap<FIntVector,FDisplay> Visible;
    TMap<FIntPoint,TArray<FSpot>> Streets;
    TArray<FSpot> Upstairs;
    TSet<TWeakObjectPtr<AActor>> FloorOwners;
    FVector Last=FVector::ZeroVector;
    bool Dirty=true;
    bool Animating=false;

    static FIntPoint Cell(FVector P)
    {
        return {FMath::FloorToInt32(P.X/2000.),FMath::FloorToInt32(P.Y/2000.)};
    }

    bool Read(bool Furniture)
    {
        TArray<uint8> Data;
        const FString FileName=Furniture?TEXT("Furniture.bin"):TEXT("Supplies.bin");
        if (!FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/TEXT("0_/Glazing")/FileName)) ||
            Data.Num()<8 || FMemory::Memcmp(Data.GetData(),Furniture?"AFF1":"AFD1",4)) return false;
        FMemoryReader File(Data);
        File.Seek(4);
        uint32 Total;
        File << Total;
        if (!Total || Total>100000 || 8+20*Total!=uint32(Data.Num())) return false;
        TArray<FSpot> Loaded;
        Loaded.Reserve(Total);
        for (uint32 I=0;I<Total;++I)
        {
            float X,Y,Z,Yaw;
            uint8 Kind,Count;
            uint16 Support;
            File << X << Y << Z << Yaw << Kind << Count << Support;
            const FVector P(X,Y,Z);
            if (P.ContainsNaN() || P.GetAbsMax()>500000 || !FMath::IsFinite(Yaw) ||
                Kind>uint8(ECitySupply::Medkit) || (!Furniture && !Count) || Support>(Furniture?4:1)) return false;
            FSpot& Spot=Loaded.Add_GetRef(FSpot{FTransform(FRotator(0,Yaw,0),P),ECitySupply(Kind),Count,
                                               !Furniture && Support!=0,{},{}});
            if (Furniture)
            {
                // Bedside, locker, TV console, printing desk and hospital cart in ny_supplies.py.
                static const FVector2D Sizes[]={{63,34.5},{60,198},{100,39},{83,27.6},{66.5,20.15}};
                Spot.Front={Sizes[Support],Support==1,{}};
            }
        }
        if (File.IsError() || !File.AtEnd()) return false;
        for (auto& Spot:Loaded) Streets.FindOrAdd(Cell(Spot.Pose.GetLocation())).Add(MoveTemp(Spot));
        return true;
    }

    static AActor* Spawn(UWorld* World,const FTransform& Pose)
    {
        AActor* Actor=World->SpawnActor<AActor>();
        if (!Actor) return nullptr;
        USceneComponent* Root=NewObject<USceneComponent>(Actor);
        Actor->SetRootComponent(Root);
        Root->SetWorldTransform(Pose);
        Root->RegisterComponent();
        return Actor;
    }

    void ShowItem(UWorld* World,FDisplay& Display,const FTransform& Pose)
    {
        if (Display.Stock.Count<=0 || Display.Item.IsValid()) return;
        if (auto* Item=Spawn(World,Pose))
        {
            Display.Item=Item;
            Item->Tags.Add("CitySupply");
            Item->Tags.Add(FCitySupplyInfo::Get(Display.Stock.Kind).Id);
            Display.Half=CitySupplyArt::Build(Item,Display.Stock.Kind)*.5;
        }
    }

    void Show(UWorld* World,const FSpot& Spot,const FVector& Player)
    {
        const FVector P=Spot.Pose.GetLocation();
        // Most loose items are smaller than 25 cm. Keep adjacent furniture in
        // view but do not spawn a whole block's contents for the two eyes.
        constexpr double Radius = PLATFORM_ANDROID ? 950. : 1450.;
        constexpr double Height = PLATFORM_ANDROID ? 280. : 430.;
        if (FMath::Abs(P.Z-Player.Z)>Height || FVector::DistSquared2D(P,Player)>FMath::Square(Radius)) return;
        const FIntVector Key(FMath::RoundToInt32(P.X),FMath::RoundToInt32(P.Y),FMath::RoundToInt32(P.Z));
        auto* Saved=Remaining.Find(Key);
        if (Saved && Saved->RefillAt)
        {
            Saved->Restock(World->GetTimeSeconds(),Spot.Count);
            if (Saved->RefillAt) NextRefill=FMath::Min(NextRefill,Saved->RefillAt);
        }
        if (auto* Existing=Visible.Find(Key))
        {
            Existing->Wanted=true;
            if (Saved && Saved->Count && !Existing->Stock.Count)
            {
                Existing->Stock=*Saved;
                FTransform Pose=Spot.Pose;
                if (Spot.Case) Pose.AddToTranslation(FVector(0,0,56));
                ShowItem(World,*Existing,Pose);
            }
            return;
        }
        const auto Stock=Saved?*Saved:FCitySupplyStock::Fresh(Spot.Kind,Spot.Count);
        if (!Stock.Count && !Spot.Case && !Spot.Front.IsSet()) return;
        auto& Display=Visible.Add(Key);
        Display.Wanted=true;
        Display.Stock=Stock;
        FTransform Pose=Spot.Pose;
        if (Spot.Front.IsSet())
        {
            AActor* Stand=Spawn(World,Pose);
            if (!Stand) { Visible.Remove(Key); return; }
            Stand->Tags.Add(Spot.Front.Door?"SupplyCabinet":"SupplyDrawer");
            Display.Stand=Stand;
            Display.Storage=MakeUnique<FStorageMotion>();
            auto& Storage=*Display.Storage;
            Storage.Build(Stand,Spot.Front);
            Storage.Open=Opened.Contains(Key);
            Storage.Progress=Storage.Open?1.f:0.f;
            if (Storage.Open) ShowItem(World,Display,Pose);
            Storage.Position(Display.Item.Get());
            return;
        }
        if (Spot.Case)
        {
            if (AActor* Stand=Spawn(World,Pose))
            {
                CitySupplyArt::AddCase(Stand);
                Display.Stand=Stand;
            }
            Pose.AddToTranslation(FVector(0,0,56));
        }
        ShowItem(World,Display,Pose);
    }

    void Animate(float Seconds)
    {
        if (!Animating) return;
        Animating=false;
        for (auto& Pair:Visible)
        {
            auto& Display=Pair.Value;
            auto* Storage=Display.Storage.Get();
            if (!Storage || !Storage->Moving()) continue;
            Storage->Progress=FMath::Clamp(Storage->Progress+(Storage->Open?1.f:-1.f)*Seconds/.38f,0.f,1.f);
            Storage->Position(Display.Item.Get());
            if (Storage->Moving()) Animating=true;
            else if (!Storage->Open)
            {
                if (auto* Item=Display.Item.Get()) Item->Destroy();
                Display.Item.Reset();
            }
        }
    }

    void Stream(UWorld* World,const FVector& Player)
    {
        // One streamed floor may own dozens of drawers and loose items.
        // Check its lifetime once, still cleaning up on the exact unload frame.
        bool Unloaded=false;
        for (auto It=FloorOwners.CreateIterator();It;++It)
            if (!(*It).IsValid()) { It.RemoveCurrent(); Unloaded=true; }
        if (Unloaded)
        {
            Upstairs.RemoveAllSwap([](const FSpot& Spot){return !Spot.Floor.IsValid();});
            Dirty=true;
        }
        if (!Dirty && World->GetTimeSeconds()<NextRefill && FVector::DistSquared(Player,Last)<3600.) return;
        // Only nearby cooldowns wake a stationary player. Distant locations
        // reconcile their timestamps when the street or floor streams back in.
        NextRefill=TNumericLimits<double>::Max();
        Last=Player;
        Dirty=false;
        for (auto& Pair:Visible) Pair.Value.Wanted=false;
        const FIntPoint Center=Cell(Player);
        for (int32 X=-1;X<=1;++X)
            for (int32 Y=-1;Y<=1;++Y)
                if (const auto* List=Streets.Find(Center+FIntPoint(X,Y)))
                    for (const auto& Spot:*List) Show(World,Spot,Player);
        for (const auto& Spot:Upstairs) Show(World,Spot,Player);
        for (auto It=Visible.CreateIterator();It;++It)
        {
            auto& Display=It.Value();
            if (Display.Wanted) continue;
            if (Display.Storage) Display.Storage->Restore();
            if (auto* Actor=Display.Item.Get()) Actor->Destroy();
            if (auto* Actor=Display.Stand.Get()) Actor->Destroy();
            It.RemoveCurrent();
        }
    }

    void Toggle(UWorld* World,FIntVector Key,FDisplay& Display)
    {
        auto& Storage=*Display.Storage;
        if (Storage.Moving()) return;
        Animating=true;
        Storage.Open=!Storage.Open;
        auto PlayFront=[World](const FStorageMotion& Part, float Gain)
        {
            const auto& Front=Part.Front;
            const FName Cue=ItemFoley::FrontCue(Front.Door,Front.Size.Y,Part.Open);
            const float Pitch=Front.Door ? 1.f : FMath::Clamp(float(1.16-.002*Front.Size.X),.88f,1.1f);
            UAshFarmFoley::At(World,Cue,Part.Closed.GetLocation(),Gain,Pitch);
        };
        PlayFront(Storage,.73f);
        if (!Storage.Open)
        {
            Opened.Remove(Key);
            return;
        }
        // Slide the previous tray back in before searching a lower one.
        // Adjacent locker handles also need clearance for the door swing.
        for (auto& Pair:Visible)
        {
            auto* Other=Pair.Value.Storage.Get();
            if (!Other || !Other->Open || Other==&Storage) continue;
            const FVector Offset=Storage.Closed.InverseTransformPosition(Other->Closed.GetLocation());
            if (FMath::Abs(Offset.X)>10 || FMath::Abs(Offset.Z)>240) continue;
            const double Gap=(Storage.Front.Size.X+Other->Front.Size.X)*.5;
            if (FMath::Abs(Offset.Y)<Gap+(Storage.Front.Door?12.:-2.))
            {
                Other->Open=false;
                PlayFront(*Other,.43f);
                Opened.Remove(Pair.Key);
            }
        }
        Opened.Add(Key);
        ShowItem(World,Display,Storage.Closed);
        Storage.Position(Display.Item.Get());
    }

    // Intersect the reticle with the item in its own axes. No physics body:
    // food cannot catch bullets, support the player or obstruct a doorway.
    FDisplay* Target(AFarmPlayerController& PC,FIntVector& Key,bool& OnFront,const FTransform* Aim,FVector* OutContact)
    {
        const APawn* Pawn=PC.GetPawn();
        if (!Pawn || PC.GetViewTarget()!=Pawn || !PC.HasFieldControl()) return nullptr;
        FVector Eye;
        FRotator Rotation;
        PC.GetPlayerViewPoint(Eye,Rotation);
        const FVector Camera=Eye;
        if (Aim) Eye=Aim->GetLocation();
        const FVector Dir=Aim ? Aim->GetRotation().GetForwardVector() : Rotation.Vector();
        const FVector PlayerPosition=Pawn->GetActorLocation();
        double Best=PC.IsFirstPerson()?300.:650.;
        FDisplay* Result=nullptr;
        for (auto& Pair:Visible)
        {
            auto& Display=Pair.Value;
            auto Test=[&](const FTransform& Pose,FVector Extent,bool Panel)
            {
                if (FVector::DistSquared(Pose.GetLocation(),PlayerPosition)>FMath::Square(250.)) return;
                const FVector Start=Pose.InverseTransformPosition(Eye);
                FVector Hit,Normal;
                float Time;
                if (!FMath::LineExtentBoxIntersection(FBox(-Extent,Extent),Start,Start+Pose.InverseTransformVector(Dir)*Best,
                                                      FVector::ZeroVector,Hit,Normal,Time)) return;
                Best*=Time;
                Key=Pair.Key;
                Result=&Display;
                OnFront=Panel;
            };
            if (const auto* Storage=Display.Storage.Get())
            {
                // Open trays can move into range even when the closed face is out of reach.
                if (!Storage->Open && Storage->Progress<=0 &&
                    FVector::DistSquared(Storage->Closed.GetLocation(),PlayerPosition)>FMath::Square(250.)) continue;
                if (Storage->Closed.InverseTransformPosition(Eye).X>=0) continue;
                const auto Size=Storage->Front.Size;
                // Both the recess and the moving face remain usable after opening.
                Test(Storage->Closed,FVector(3,Size.X*.5,Size.Y*.5),true);
                if (Storage->Progress>0)
                {
                    const FVector Extent(3,Storage->Width()*.5,Size.Y*.5);
                    Test(Storage->Face(),Extent,true);
                    if (Storage->Other.IsValid()) Test(Storage->Face(true),Extent,true);
                    // Catch the bottom of an open tray before a lower drawer or
                    // the warehouse behind it. Items rest above this plane.
                    FTransform Base=Storage->Tray();
                    Base.AddToTranslation(FVector(0,0,-1));
                    const double Depth=Storage->Front.Door?12.5:Storage->Front.Existing.IsValid()?23.:18.;
                    Test(Base,FVector(Depth,Size.X*.5-3,1),true);
                }
                if (!Storage->Open || Storage->Moving()) continue;
            }
            if (const auto* Item=Display.Item.Get(); Item && Display.Stock.Count)
            {
                FTransform Pose=Item->GetActorTransform();
                Pose.AddToTranslation(FVector(0,0,Display.Half.Z));
                Test(Pose,Display.Half+FVector(5,5,4),false);
            }
        }
        if (!Result) return nullptr;
        UWorld* World=PC.GetWorld();
        auto* Windows=World->GetSubsystem<UFarmWindowSystem>();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(SupplyPickup),true,Pawn);
        auto Blocked=[&](const FVector& From,const FVector& To)
        {
            FHitResult Hit;
            if (World->LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,Query))
            {
                // The bedside clock has a generous interaction-only box above its drawer.
                if (!Result->Storage || !Cast<AGreylineConsole>(Hit.GetActor())) return true;
                Query.AddIgnoredActor(Hit.GetActor());
                if (World->LineTraceTestByChannel(From,To,ECC_Visibility,Query)) return true;
            }
            return Windows && Windows->Intercept(From,To,Hit,true);
        };
        // Also check from the character in shoulder view to prevent reaching
        // around a wall with the camera.
        const FVector Contact=Eye+Dir*Best;
        if (Blocked(Eye,Contact) || (!PC.IsFirstPerson() && Blocked(Pawn->GetPawnViewLocation(),Contact))) return nullptr;
        if (Aim && Blocked(Camera,Contact)) return nullptr;
        if (OutContact) *OutContact=Contact;
        return Result;
    }
};

void UCitySupplies::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.IsGameWorld() || UGameplayStatics::GetCurrentLevelName(&InWorld,true)!=TEXT("Main")) return;
    Scene=MakeShared<FCitySupplyScene>();
    if (!Scene->Read(false)) UE_LOG(LogTemp,Error,TEXT("Missing or invalid Supplies.bin"));
    if (!Scene->Read(true)) UE_LOG(LogTemp,Error,TEXT("Missing or invalid Furniture.bin"));
}

void UCitySupplies::Deinitialize()
{
    Scene.Reset();
    Super::Deinitialize();
}

TStatId UCitySupplies::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UCitySupplies,STATGROUP_Tickables);
}

void UCitySupplies::Tick(float Seconds)
{
    if (!Scene) return;
    if (const auto* PC=GetWorld()->GetFirstPlayerController())
        if (const APawn* Pawn=PC->GetPawn()) Scene->Stream(GetWorld(),Pawn->GetActorLocation());
    Scene->Animate(Seconds);
}

void UCitySupplies::Place(AActor* Floor,const FTransform& Pose,ECitySupply Kind,int32 Quantity)
{
    if (!Scene || !IsValid(Floor) || Quantity<=0) return;
    Scene->FloorOwners.Add(Floor);
    Scene->Upstairs.Add(FCitySupplyScene::FSpot{Pose,Kind,Quantity,false,Floor,{}});
    Scene->Dirty=true;
}

void UCitySupplies::PlaceStorage(AActor* Owner,const FTransform& Pose,FVector2D Size,bool Door,
    ECitySupply Kind,int32 Count,UStaticMeshComponent* ExistingFront)
{
    if (!Scene || !IsValid(Owner) || Count<0) return;
    Scene->FloorOwners.Add(Owner);
    Scene->Upstairs.Add(FCitySupplyScene::FSpot{Pose,Kind,Count,false,Owner,{Size,Door,ExistingFront}});
    Scene->Dirty=true;
}

bool UCitySupplies::Focus(AFarmPlayerController& Player,FString& Prompt,bool Take,
    const FTransform* Aim,FVector* Contact)
{
    if (!Scene) return false;
    FIntVector Key;
    bool OnFront=false;
    auto* Display=Scene->Target(Player,Key,OnFront,Aim,Contact);
    auto* Kit=Player.GetExpeditionLoadout();
    if (!Display || !Kit) return false;
    auto& Stock=Display->Stock;
    if (OnFront)
    {
        auto& Storage=*Display->Storage;
        const TCHAR* Name=Storage.Front.Door?TEXT("cabinet"):TEXT("drawer");
        const TCHAR* Action=Storage.Moving()?(Storage.Open?TEXT("Opening"):TEXT("Closing")):
            Storage.Open?TEXT("Close"):TEXT("Open");
        Prompt=FString::Printf(TEXT("%s %s%s"),Action,Name,
            Storage.Open && !Storage.Moving() && !Stock.Count?TEXT("  /  Empty"):TEXT(""));
        if (Take && !Storage.Moving())
        {
            Scene->Toggle(GetWorld(),Key,*Display);
            if (Storage.Open && Player.Terminal)
                Player.Terminal->Notify(Stock.Count?
                    FString::Printf(TEXT("%s  x%d"),FCitySupplyInfo::Get(Stock.Kind).Label,Stock.Count):
                    FString(TEXT("Empty")));
        }
        return true;
    }
    const auto& Info=FCitySupplyInfo::Get(Stock.Kind);
    const auto& Reward=Stock.Reward();
    Prompt=Reward.Id!=Info.Id?FString::Printf(TEXT("Salvage %s  /  %s x%d"),Info.Label,Reward.Label,Stock.Count):
        FString::Printf(TEXT("Pick up %s  x%d"),Info.Label,Stock.Count);
    if (!Take) return true;
    const bool Hand=Info.Restore>0;
    const int32 Accepted=Hand ? (Kit->TakeInHand(Info.Id,Stock.Count)?Stock.Count:0)
                             : Kit->Loot(Reward.Id,Stock.Count);
    if (Accepted>0)
    {
        Stock.Take(Accepted,GetWorld()->GetTimeSeconds(),!Display->Storage);
        Scene->Remaining.Add(Key,Stock);
        if (Stock.RefillAt) Scene->NextRefill=FMath::Min(Scene->NextRefill,Stock.RefillAt);
        if (!Stock.Count) Display->Item->Destroy();
        if (!Hand) ItemFoley::Pick(Kit,Reward.Id);
        Prompt=FString::Printf(TEXT("%s  +%d"),Reward.Label,Accepted);
    }
    else if (Hand) Prompt=TEXT("Hands full   /   1 Use   2 Pack");
    else Prompt=Stock.Kind==ECitySupply::Medkit ? TEXT("Medkit pouch full") : TEXT("Pack or ammo reserve full");
    if (Player.Terminal) Player.Terminal->Notify(Prompt);
    return true;
}
