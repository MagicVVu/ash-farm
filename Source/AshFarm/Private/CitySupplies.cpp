#include "CitySupplies.h"

#include "CitySupplyArt.h"
#include "Components/SceneComponent.h"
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
        {"Medkit",        TEXT("Medkit"),      0}
    };
    static_assert(UE_ARRAY_COUNT(Items)==int32(ECitySupply::Medkit)+1);
    return Items[int32(Kind)];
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
    };
    struct FDisplay
    {
        TWeakObjectPtr<AActor> Item,Stand;
        FVector Half=FVector::ZeroVector;
        ECitySupply Kind=ECitySupply::Water;
        int32 Count=0;
        bool Wanted=false;
    };
    // Position stays fixed across unload/reload. Only claimed or partial
    // stacks consume persistent state in this world.
    TMap<FIntVector,int32> Remaining;
    TMap<FIntVector,FDisplay> Visible;
    TMap<FIntPoint,TArray<FSpot>> Streets;
    TArray<FSpot> Upstairs;
    FVector Last=FVector::ZeroVector;
    bool Dirty=true;

    static FIntPoint Cell(FVector P)
    {
        return {FMath::FloorToInt32(P.X/2000.),FMath::FloorToInt32(P.Y/2000.)};
    }

    bool Read()
    {
        TArray<uint8> Data;
        if (!FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/TEXT("0_/Glazing/Supplies.bin"))) ||
            Data.Num()<8 || FMemory::Memcmp(Data.GetData(),"AFD1",4)) return false;
        FMemoryReader File(Data);
        File.Seek(4);
        uint32 Total;
        File << Total;
        if (!Total || Total>100000 || 8+20*Total!=uint32(Data.Num())) return false;
        for (uint32 I=0;I<Total;++I)
        {
            float X,Y,Z,Yaw;
            uint8 Kind,Count;
            uint16 Support;
            File << X << Y << Z << Yaw << Kind << Count << Support;
            const FVector P(X,Y,Z);
            if (P.ContainsNaN() || P.GetAbsMax()>500000 || !FMath::IsFinite(Yaw) ||
                Kind>uint8(ECitySupply::Medkit) || !Count || Support>1) return false;
            Streets.FindOrAdd(Cell(P)).Add(FSpot{FTransform(FRotator(0,Yaw,0),P),ECitySupply(Kind),Count,Support!=0,{}});
        }
        return !File.IsError() && File.AtEnd();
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

    void Show(UWorld* World,const FSpot& Spot,const FVector& Player)
    {
        const FVector P=Spot.Pose.GetLocation();
        // Most loose items are smaller than 25 cm. Keep adjacent furniture in
        // view but do not spawn a whole block's contents for the two eyes.
        constexpr double Radius = PLATFORM_ANDROID ? 950. : 1450.;
        constexpr double Height = PLATFORM_ANDROID ? 280. : 430.;
        if (FMath::Abs(P.Z-Player.Z)>Height || FVector::DistSquared2D(P,Player)>FMath::Square(Radius)) return;
        const FIntVector Key(FMath::RoundToInt32(P.X),FMath::RoundToInt32(P.Y),FMath::RoundToInt32(P.Z));
        if (auto* Existing=Visible.Find(Key))
        {
            Existing->Wanted=true;
            return;
        }
        const int32* Saved=Remaining.Find(Key);
        const int32 Count=Saved?*Saved:Spot.Count;
        if (!Count && !Spot.Case) return;
        auto& Display=Visible.Add(Key);
        Display.Wanted=true;
        Display.Kind=Spot.Kind;
        Display.Count=Count;
        FTransform Pose=Spot.Pose;
        if (Spot.Case)
        {
            if (AActor* Stand=Spawn(World,Pose))
            {
                CitySupplyArt::AddCase(Stand);
                Display.Stand=Stand;
            }
            Pose.AddToTranslation(FVector(0,0,56));
        }
        if (Count)
            if (AActor* Item=Spawn(World,Pose))
            {
                Display.Item=Item;
                Item->Tags.Add("CitySupply");
                Item->Tags.Add(FCitySupplyInfo::Get(Spot.Kind).Id);
                Display.Half=CitySupplyArt::Build(Item,Spot.Kind)*.5;
            }
    }

    void Stream(UWorld* World,const FVector& Player)
    {
        Dirty|=Upstairs.RemoveAllSwap([](const FSpot& Spot){return !Spot.Floor.IsValid();})>0;
        if (!Dirty && FVector::DistSquared(Player,Last)<3600.) return;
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
            if (auto* Actor=Display.Item.Get()) Actor->Destroy();
            if (auto* Actor=Display.Stand.Get()) Actor->Destroy();
            It.RemoveCurrent();
        }
    }

    // Intersect the reticle with the item in its own axes. No physics body:
    // food cannot catch bullets, support the player or obstruct a doorway.
    FDisplay* Target(AFarmPlayerController& PC,FIntVector& Key,const FTransform* Aim,FVector* OutContact)
    {
        const APawn* Pawn=PC.GetPawn();
        if (!Pawn || PC.GetViewTarget()!=Pawn || !PC.HasFieldControl()) return nullptr;
        FVector Eye;
        FRotator Rotation;
        PC.GetPlayerViewPoint(Eye,Rotation);
        const FVector Camera=Eye;
        if (Aim) Eye=Aim->GetLocation();
        const FVector Dir=Aim ? Aim->GetRotation().GetForwardVector() : Rotation.Vector();
        double Best=PC.IsFirstPerson()?300.:650.;
        FDisplay* Result=nullptr;
        for (auto& Pair:Visible)
        {
            auto& Display=Pair.Value;
            const auto* Item=Display.Item.Get();
            if (!Item || !Display.Count) continue;
            const FVector Center=Item->GetActorLocation()+FVector(0,0,Display.Half.Z);
            if (FVector::DistSquared(Center,Pawn->GetActorLocation())>FMath::Square(250.)) continue;
            const FQuat R=Item->GetActorQuat();
            const FVector Extent=Display.Half+FVector(5,5,4);
            const FVector Start=R.UnrotateVector(Eye-Center);
            FVector Hit,Normal;
            float Time;
            if (!FMath::LineExtentBoxIntersection(FBox(-Extent,Extent),Start,Start+R.UnrotateVector(Dir)*Best,
                                                   FVector::ZeroVector,Hit,Normal,Time)) continue;
            Best*=Time;
            Key=Pair.Key;
            Result=&Display;
        }
        if (!Result) return nullptr;
        UWorld* World=PC.GetWorld();
        auto* Windows=World->GetSubsystem<UFarmWindowSystem>();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(SupplyPickup),true,Pawn);
        auto Blocked=[&](const FVector& From,const FVector& To)
        {
            FHitResult Hit;
            return World->LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,Query) ||
                (Windows && Windows->Intercept(From,To,Hit,true));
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
    if (!Scene->Read())
    {
        Scene->Streets.Reset();
        UE_LOG(LogTemp,Error,TEXT("Missing or invalid Supplies.bin"));
    }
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
    if (Scene)
        if (const auto* PC=GetWorld()->GetFirstPlayerController())
            if (const APawn* Pawn=PC->GetPawn()) Scene->Stream(GetWorld(),Pawn->GetActorLocation());
}

void UCitySupplies::Place(AActor* Floor,const FTransform& Pose,ECitySupply Kind,int32 Quantity)
{
    if (!Scene || !IsValid(Floor) || Quantity<=0) return;
    Scene->Upstairs.Add(FCitySupplyScene::FSpot{Pose,Kind,Quantity,false,Floor});
    Scene->Dirty=true;
}

bool UCitySupplies::Focus(AFarmPlayerController& Player,FString& Prompt,bool Take,
    const FTransform* Aim,FVector* Contact)
{
    if (!Scene) return false;
    FIntVector Key;
    auto* Display=Scene->Target(Player,Key,Aim,Contact);
    auto* Kit=Player.GetExpeditionLoadout();
    if (!Display || !Kit) return false;
    const auto& Info=FCitySupplyInfo::Get(Display->Kind);
    const bool Owned=(Display->Kind==ECitySupply::Rifle && Kit->HasRifle()) ||
        (Display->Kind==ECitySupply::Laser && Kit->Owns(EFieldWeapon::Laser));
    Prompt=Owned?FString::Printf(TEXT("%s already owned"),Info.Label):
        FString::Printf(TEXT("Pick up %s  x%d"),Info.Label,Display->Count);
    if (!Take) return true;
    const int32 Accepted=Kit->Loot(Info.Id,Display->Count);
    if (Accepted>0)
    {
        Display->Count-=Accepted;
        Scene->Remaining.Add(Key,Display->Count);
        if (!Display->Count) Display->Item->Destroy();
        Kit->PlayPickup();
        Prompt=FString::Printf(TEXT("%s  +%d"),Info.Label,Accepted);
    }
    else if (!Owned) Prompt=Display->Kind==ECitySupply::Medkit ? TEXT("Medkit pouch full") : TEXT("Pack or ammo reserve full");
    if (Player.Terminal) Player.Terminal->Notify(Prompt);
    return true;
}
