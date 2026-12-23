#include "BasinPopulation.h"
#include "CombatSubsystem.h"
#include "BasinSelection.h"
#include "CitySiege.h"
#include "Engine/World.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "EngineUtils.h"
#include "FarmPlayerController.h"
#include "FarmSeason.h"
#include "FarmTerminal.h"
#include "FarmDisaster.h"
#include "GameFramework/Pawn.h"

void ABasinAnimal::Populate(UWorld* World)
{
    if (!World || TActorIterator<ABasinPopulation>(World)) return;
    World->SpawnActor<ABasinPopulation>();
}

ABasinPopulation::ABasinPopulation()
{
    PrimaryActorTick.bCanEverTick=true;
    // At full jetpack boost this is about 84 m per check. Keep additions
    // staggered so even a district crossing never spawns an entire roster.
    PrimaryActorTick.TickInterval=.75f;
}

void ABasinPopulation::BeginPlay()
{
    Super::BeginPlay();
    AddFarmRanges();
    Sites.Reserve(Sites.Num()+UE_ARRAY_COUNT(Basin::SurveyedRanges));
    for (const auto& Row:Basin::SurveyedRanges)
        AddRange(Row.Leader,Row.Kind,Row.Label,FVector(Row.North,Row.East,Row.Altitude),Row.Yaw);
    Refresh(true);
    // Keep the small shared part library alive for this season. Moving into another
    // district no longer needs to load a dozen joint meshes in one settlement frame.
    TArray<FSoftObjectPath> Library;
    ABasinAnimal::GatherRigPaths(Library);
    RigCache=UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Library));
}

void ABasinPopulation::AddRange(int32 Id,FName Species,const FString& Name,FVector Centre,double Yaw)
{
    auto& Site=Sites.Add(Id);
    Site.Name=Name;
    Site.Centre=Centre;
    Site.Species=Species;
    const bool Moth=Species=="Moth", Veil=Species=="Veil", Maw=Species=="Maw";
    const bool Bird=Basin::FBehaviour::IsBird(Species);
    const bool Small=Species=="Jerboa" || Species=="Armadillo" || Species=="Fox" || Basin::CitySpecies(Species)!=nullptr;
    const int32 Count=Basin::FamilySize(Species,Id);
    const FVector Forward=FRotator(0,Yaw,0).Vector();
    const FVector Side(-Forward.Y,Forward.X,0.);
    for (int32 I=0;I<Count;++I)
    {
        const bool Young=I>=2;
        const bool Independent=I==1 && (Species=="Jerboa" || Species=="Ram" || Species=="Stag");
        // Every flyer reads the leader's signal directly. An escort's own
        // "Escort" action would hide the instruction to stay high in a dive.
        const bool SecondGuide=Young && (Species=="Fox" || (I==3 && !Bird && !Moth));
        const int32 Guide=I==0 || Independent ? 0 : SecondGuide ? Id+1 : Id;
        const float Scale=I==0?1.f:I==1?(Maw || Veil?.75f:.91f):Maw || Veil?.42f:I==2?.58f:.49f;
        float Start=.52f-.075f*I;
        TArray<FVector> Route;
        if (Bird || Moth || Veil)
        {
            const double Spread=I==0?0.:I==1?1.:I==2?-1.:.4;
            const double Span=Spread*(Veil?700.:Moth?21.:420.);
            const FVector Radius=Veil?FVector(3000,2350,160):Moth?FVector(175,130,25):FVector(1450,1100,90);
            Route={Centre+FVector(0,0,I*(Veil?310.:Moth?14.:64.)),Radius+FVector(Span,Span,0.)};
            Start=((Id/10)%9)*.10f+(Moth?float(I)/Count:-I*(Veil?.13f:.051f));
        }
        else if (Maw)
        {
            // The six-legged adult needs a much wider turning circle than a grazer.
            // Keep the den at the back, away from the patrol even during a pivot.
            const double Across=I==0?-126.:I==1?253.:-235.;
            const double Begin=I==0?70.:-475.;
            const double End=I==0?475.:-356.;
            Route={Centre+Forward*Begin+Side*Across,Centre+Forward*End+Side*Across};
        }
        else
        {
            // Put the young between the adults within the surveyed envelope.
            const double Spacing=Small?130.:175.;
            const double Lane=(Count==3 ? (I==0?-1.:I==1?1.:0.) : (I==0?-1.5:I==1?1.5:I==2?-.5:.5))*Spacing;
            const double Run=Small?318.:455.;
            Route={Centre-Forward*Run+Side*Lane,
                Centre+Side*(Lane*.94),
                Centre+Forward*Run+Side*Lane};
            if (Species=="Fox") Start=I==0?.08f:.15f;
        }
        Site.Members.Add({Id+I,Guide,Young,MoveTemp(Route),Start,Scale});
    }
}

bool ABasinPopulation::Settle(int32 Id)
{
    auto& Site=Sites[Id];
    TMap<int32,ABasinAnimal*> Present;
    for (const auto& Member:Site.Members)
    {
        ABasinAnimal* Animal=GetWorld()->SpawnActor<ABasinAnimal>();
        if (!Animal) break;
        Site.Residents.Add(Animal);
        Animal->ClanId=Id;
        Animal->HabitatName=Site.Name;
        Animal->Leader=Member.Tag==Id?Animal:Present.FindRef(Id);
        Animal->Guide=Present.FindRef(Member.Guide);
        Animal->bYoung=Member.Young;
        const auto* Saved=Tracks.Find(Member.Tag);
        if (!Animal->Leader.IsValid() || (Member.Guide && !Animal->Guide.IsValid()) ||
            !Animal->Settle(*this,Site.Species,Member.Tag,Member.Route,Saved?Saved->Progress:Member.Start,Member.Size))
            break;
        if (Saved)
        {
            Animal->Journal=Saved->Journal;
            Animal->Life=Saved->Life;
            // Never resume a charge, warning or flight reaction from a previous visit.
            Animal->Life.Action="Watch";
            Animal->Life.Alarm=Animal->Life.PhaseLeft=Animal->Life.Hold=0.f;
        }
        if (Member.Tag!=Id) Animal->AddTickPrerequisiteActor(Animal->Leader.Get());
        if (Member.Guide && Member.Guide!=Id) Animal->AddTickPrerequisiteActor(Animal->Guide.Get());
        Present.Add(Member.Tag,Animal);
    }
    if (Present.Num()!=Site.Members.Num())
    {
        UE_LOG(LogTemp,Warning,TEXT("Fauna: rejected family %d at %s"),Id,*Site.Name);
        for (auto A:Site.Residents) if (A.IsValid()) A->Destroy();
        Site.Residents.Reset();
        Site.EligibleAt=GetWorld()->GetTimeSeconds()+90.;
        return false;
    }
    Site.SettledAt=GetWorld()->GetTimeSeconds();
    return true;
}

bool ABasinPopulation::EnsureCombatProbeMaw()
{
    for (auto& Pair:Sites)
    {
        auto& Site=Pair.Value;
        if (Site.Species!=TEXT("Maw") || Site.bCombatDefeated) continue;
        Site.EligibleAt=0.;
        if (Site.Residents.IsEmpty() && !Settle(Pair.Key)) return false;
        LinkResidents();
        return !Site.Residents.IsEmpty();
    }
    return false;
}

bool ABasinPopulation::DefeatClan(int32 Id)
{
    auto* Site=Sites.Find(Id);
    if (!Site || Site->bCombatDefeated || Site->Species!="Maw") return false;
    const FVector TrophySite=Site->Centre;
    Site->bCombatDefeated=true;
    bDefeatingClan=true;
    for (auto Weak:Site->Residents)
        if (ABasinAnimal* Animal=Weak.Get()) Animal->Destroy();
    Site->Residents.Reset();
    Site->EligibleAt=DBL_MAX;
    bDefeatingClan=false;
    if (auto* Combat=GetWorld()->GetSubsystem<UCombatSubsystem>())
        Combat->RegisterMonsterTrophy(Id,TrophySite);
    LinkResidents();
    return true;
}

void ABasinPopulation::Retire(ABasinAnimal& Animal)
{
    auto& Saved=Tracks.FindOrAdd(Animal.Number);
    Saved.Life=Animal.Life;
    Saved.Journal=Animal.Journal;
    Saved.Progress=Animal.IsAirborne()?Animal.OrbitPhase/UE_TWO_PI:Animal.Distance/Animal.Length;
    Animal.Destroy();
}

void ABasinPopulation::ResolveBlast(int32 Id)
{
    auto* Site=Sites.Find(Id);
    if (!Site || Site->bCombatDefeated) return;
    // Residents are in settlement order, with the original leader first. Keep
    // habitat and journal IDs stable even if another adult takes over.
    ABasinAnimal* Head=nullptr;
    for (auto Weak:Site->Residents)
    {
        auto* A=Weak.Get();
        if (A && !A->bYoung && !A->bCombatDefeated) { Head=A; break; }
    }
    if (!Head)
    {
        // Unaccompanied young retreat with the family until a later visit.
        Dismiss(Id,90.);
        return;
    }
    for (auto Weak:Site->Residents)
    {
        auto* A=Weak.Get();
        if (!A || A->bCombatDefeated) continue;
        if (A->Leader.Get()!=Head)
        {
            if (auto* Old=A->Leader.Get()) A->RemoveTickPrerequisiteActor(Old);
            A->Leader=Head;
            if (A!=Head) A->AddTickPrerequisiteActor(Head);
        }
        if (auto* Guide=A->Guide.Get(); Guide && (A==Head || Guide->bCombatDefeated))
        {
            A->RemoveTickPrerequisiteActor(Guide);
            A->Guide=A==Head ? nullptr : Head;
            if (A->IsAirborne()) A->PhaseOffset=A->OrbitPhase-Head->OrbitPhase;
        }
    }
    for (int32 I=Site->Residents.Num()-1; I>=0; --I)
    {
        auto* A=Site->Residents[I].Get();
        if (A && !A->bCombatDefeated) continue;
        Site->Residents.RemoveAt(I);
        if (A) Retire(*A);
    }
}

void ABasinPopulation::Dismiss(int32 Id,double Cooldown)
{
    auto& Site=Sites[Id];
    for (auto A:Site.Residents) if (A.IsValid()) Retire(*A);
    Site.Residents.Reset();
    Site.EligibleAt=GetWorld()->GetTimeSeconds()+Cooldown;
}

void ABasinPopulation::LinkResidents()
{
    const auto Herd=ABasinAnimal::Census(GetWorld());
    for (auto* A:Herd)
    {
        A->Family.Reset();
        A->Neighbours.Reset();
        for (auto* B:Herd)
        {
            if (A->ClanId==B->ClanId) A->Family.Add(B);
            else if (A->IsLeader() && (B->IsLeader() || (B->Life.Species=="Jerboa" && !B->bYoung)))
                A->Neighbours.Add(B);
        }
    }
}

bool ABasinPopulation::IsWatching() const
{
    const auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
    if (!PC) return false;
    const FName Page=PC->Terminal ? PC->Terminal->GetPage() : NAME_None;
    return Page=="Wildlife" || Page=="Observe" || Cast<ABasinAnimal>(PC->GetViewTarget())!=nullptr;
}

void ABasinPopulation::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
#if WITH_EDITOR
    if (bPreview) return;
#endif
    if (!IsWatching()) Refresh(false);
    // Sample the city once per population check, even when the guide pins
    // its subjects. Only a leader needs to see danger to alert the family.
    TArray<FVector,TInlineAllocator<2>> Threats;
    for (TActorIterator<ACityTitan> It(GetWorld()); It; ++It)
        if (!It->IsDead()) Threats.Add(It->GetActorLocation());
    if (!Threats.IsEmpty() || bHadThreat)
    {
        for (TActorIterator<ABasinAnimal> It(GetWorld()); It; ++It)
        {
            if (!It->IsLeader() || !Basin::CitySpecies(It->GetSpecies())) continue;
            const FVector Location=It->GetActorLocation();
            const double Reach=It->IsAirborne()?7200.:4600.;
            It->bCityThreat=Threats.ContainsByPredicate([Location,Reach](const FVector& P)
            {
                return FVector::DistSquared2D(P,Location)<Reach*Reach;
            });
        }
    }
    bHadThreat=!Threats.IsEmpty();
}

void ABasinPopulation::Refresh(bool Initial)
{
    UWorld* World=GetWorld();
    const auto* Clock=World->GetGameState<AFarmSeason>();
    auto* PC=Cast<AFarmPlayerController>(World->GetFirstPlayerController());
    if (!Clock || !Clock->Result.IsNone() || !PC || !PC->GetPawn()) return;
    const double Now=World->GetTimeSeconds();
    const FVector Visitor=PC->GetPawn()->GetActorLocation();
    const auto* Disaster=World->GetSubsystem<UFarmDisasterSubsystem>();
    const bool Hazard=Disaster && !Disaster->GetActiveType().IsNone();
    FVector Eye;
    FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    const FVector Look=View.Vector();
    auto Close=[&](FVector P)
    {
        if (FVector::Dist(Visitor,P)<1500.) return true;
        const FVector Ray=P-Eye;
        return Ray.Size()<4200. && Look.Dot(Ray.GetSafeNormal())>.48;
    };

    TArray<Basin::FCandidate> Pool;
    Pool.Reserve(24);
    TArray<int32,TInlineAllocator<12>> Active;
    for (const auto& Pair:Sites)
    {
        const auto& Site=Pair.Value;
        if (Site.bCombatDefeated) continue;
        const double Range=FVector::Dist2D(Visitor,Site.Centre);
        const bool Live=!Site.Residents.IsEmpty();
        bool Protected=false;
        if (Live)
        {
            Active.Add(Pair.Key);
            if (Range>Basin::DepartureRadius || Site.Residents.ContainsByPredicate(
                [](const TWeakObjectPtr<ABasinAnimal>& A){ return !A.IsValid(); })) continue;
            Protected=Now-Site.SettledAt<12. || (Hazard && Range<6000.);
            for (auto A:Site.Residents) Protected |= Close(A->GetActorLocation());
        }
        else
        {
            if (Now<Site.EligibleAt || Range>Basin::ArrivalRadius) continue;
            if (!Initial)
            {
                // Test the actual landing point of each returning animal, including
                // different orbits and elevations. Never materialise a herd at our feet.
                bool Visible=false;
                for (const auto& M:Site.Members)
                {
                    const auto* Saved=Tracks.Find(M.Tag);
                    const float T=Saved?Saved->Progress:M.Start;
                    const auto& R=M.Route;
                    if (Basin::FBehaviour::IsBird(Site.Species) || Site.Species=="Moth" || Site.Species=="Veil")
                    {
                        const float Phi=T*UE_TWO_PI;
                        Visible|=Close(R[0]+R[1]*FVector(FMath::Cos(Phi),FMath::Sin(Phi),FMath::Sin(2.f*Phi)));
                    }
                    else
                    {
                        // Check all lane vertices too, since the route bends with the terrain.
                        Visible|=Close(FMath::Lerp(R[0],R.Last(),T));
                        for (const auto& P:R) Visible|=Close(P);
                    }
                    if (Visible) break;
                }
                if (Visible) continue;
            }
        }
        Pool.Add({Pair.Key,Site.Species,Site.Members.Num(),Range,Live,Protected});
    }
    const auto Chosen=Basin::SelectFamilies(MoveTemp(Pool),Clock->Day,Clock->Minute);
    bool Changed=false;
    for (int32 Id:Active)
    {
        if (Chosen.Contains(Id)) continue;
        const bool Far=FVector::Dist2D(Visitor,Sites[Id].Centre)>Basin::DepartureRadius;
        Dismiss(Id,Far?9.:24.);
        Changed=true;
    }
    int32 Slots=Initial?3:1;
    for (int32 Id:Chosen)
    {
        if (!Sites[Id].Residents.IsEmpty()) continue;
        Changed|=Settle(Id);
        if (--Slots==0) break;
    }
    if (Changed) LinkResidents();
}

#if WITH_EDITOR
bool ABasinPopulation::PreviewFamilies(const TArray<int32>& LeaderTags)
{
    if (GetWorld()->WorldType!=EWorldType::PIE || IsWatching() || LeaderTags.Num()>Basin::MaxFamilies)
        return false;
    int32 Total=0;
    for (int32 Id:LeaderTags)
    {
        if (!Sites.Contains(Id)) return false;
        Total+=Sites[Id].Members.Num();
    }
    if (Total>ABasinAnimal::PopulationLimit()) return false;
    bPreview=!LeaderTags.IsEmpty();
    for (auto& Pair:Sites)
    {
        if (!Pair.Value.Residents.IsEmpty() && !LeaderTags.Contains(Pair.Key)) Dismiss(Pair.Key,0.);
        Pair.Value.EligibleAt=0.;
    }
    bool OK=true;
    for (int32 Id:LeaderTags) if (Sites[Id].Residents.IsEmpty()) OK&=Settle(Id);
    LinkResidents();
    return OK;
}
#endif

FString ABasinAnimal::Distribution(UWorld* World,FName Tab)
{
    if (!World) return {};
    TActorIterator<ABasinPopulation> Population(World);
    if (!Population) return {};
    const auto* PC=World->GetFirstPlayerController();
    const FVector Visitor=PC && PC->GetPawn()?PC->GetPawn()->GetActorLocation():FVector::ZeroVector;
    struct FEntry { FName Kind; const TCHAR* Name; const TCHAR* When; };
    static const TArray<FEntry> Index=[]{
        TArray<FEntry> List={
        {"Ram",TEXT("Starridge Sheep"),TEXT("Dawn & dusk")},{"Stag",TEXT("Starhorn Deer"),TEXT("Day")},
        {"Armadillo",TEXT("Saltback Armadillo"),TEXT("Dusk to morning")},{"Jerboa",TEXT("Glowtail Jerboa"),TEXT("Night to dawn")},
        {"Fox",TEXT("Ash Fox"),TEXT("Night to dawn")},{"Crane",TEXT("Sailwing Crane"),TEXT("Day")},
        {"Kite",TEXT("Rustwing Kite"),TEXT("Day")},{"Moth",TEXT("Mirror Moth"),TEXT("Night to dawn")},
        {"Maw",TEXT("Riftjaw"),TEXT("Dusk to dawn")},{"Veil",TEXT("Eclipse Wraith"),TEXT("Night")}
        };
        for (const auto& Species:Basin::CityCatalogue())
            List.Add({Species.Kind,Species.Name,Species.Window});
        return List;
    }();
    TArray<FString> Lines;
    for (const auto& Row:Index)
    {
        Basin::FBehaviour Life;
        Life.Species=Row.Kind;
        if (Tab!=(Life.Monster()?FName("FieldBeasts"):Life.Flying()?FName("FieldAir"):FName("FieldLand"))) continue;
        TArray<const Basin::FRangePlan*> Nearby;
        for (const auto& Pair:Population->Sites)
            if (Pair.Value.Species==Row.Kind) Nearby.Add(&Pair.Value);
        Nearby.Sort([&](const Basin::FRangePlan& A,const Basin::FRangePlan& B)
        {
            return FVector::DistSquared2D(Visitor,A.Centre)<FVector::DistSquared2D(Visitor,B.Centre);
        });
        if (Nearby.Num()<2) continue;
        const FVector Delta=Nearby[0]->Centre-Visitor;
        static const TCHAR* Compass[]={TEXT("N"),TEXT("NE"),TEXT("E"),TEXT("SE"),TEXT("S"),TEXT("SW"),TEXT("W"),TEXT("NW")};
        const int32 Bearing=(FMath::RoundToInt(Delta.Rotation().Yaw/45.)+8)%8;
        Lines.Add(FString::Printf(TEXT("%s   ·   %s   ·   %s (%s %.0f m), %s & more · %d sites"),
            Row.Name,Row.When,*Nearby[0]->Name,Compass[Bearing],Delta.Size2D()*.01,*Nearby[1]->Name,Nearby.Num()));
    }
    return FString::Join(Lines,TEXT("\n"));
}
