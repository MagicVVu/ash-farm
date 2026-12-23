#include "CityStoreys.h"
#include "StoreyPlan.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"

FString Storeys::FBuilding::Deck(int32 Index) const
{
    const int32 Floor=Stops[Index].Floor;
    const bool Second=Index>0 && Stops[Index-1].Floor==Floor;
    const bool First=Stops.IsValidIndex(Index+1) && Stops[Index+1].Floor==Floor;
    return FString::Printf(TEXT("%02dF%s"),Floor,Second?TEXT(" B"):First?TEXT(" A"):TEXT(""));
}

namespace
{
FIntPoint Tile(const FVector& P)
{
    constexpr double Cell=3200.;
    return FIntPoint(FMath::FloorToInt32(P.X/Cell),FMath::FloorToInt32(P.Y/Cell));
}
struct FAddress { int32 Building,Index; };

FVector Foot(const APawn* Pawn)
{
    FVector P=Pawn->GetActorLocation();
    if (const auto* C=Cast<ACharacter>(Pawn)) P.Z-=C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    return P;
}
}

struct FCityInteriorScene
{
    TArray<Storeys::FBuilding> Buildings;
    TArray<FAddress> Addresses;
    TMap<FIntPoint,TArray<int32>> Grid;
    TMap<int32,TWeakObjectPtr<AActor>> Live;
    FVector Last=FVector::ZeroVector;
    bool Placed=false;

    bool Read()
    {
        // Little-endian format shared with ny_storeys.py. Never reinterpret
        // disk records as UE structs (LWC vectors, padding and endianness).
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("0_/Glazing/Storeys.bin"))) ||
            Bytes.Num()<12 || FMemory::Memcmp(Bytes.GetData(),"AFS1",4)!=0) return false;
        FMemoryReader File(Bytes);
        File.Seek(4);
        uint32 N,Total;
        File << N << Total;
        if (!N || N>10000 || Total>100000 || 12+uint64(N)*56+uint64(Total)*28!=uint64(Bytes.Num())) return false;
        Buildings.Reserve(N);
        Addresses.Reserve(Total);
        for (uint32 I=0;I<N;++I)
        {
            if (File.TotalSize()-File.Tell()<56) return false;
            ANSICHAR Name[49]={};
            File.Serialize(Name,48);
            float Yaw;
            uint8 Kind,Style;
            uint16 Count;
            File << Yaw << Kind << Style << Count;
            if (Count<2 || Count>128 || Kind>4 || Style>16 ||
                !FMath::IsFinite(Yaw) || File.TotalSize()-File.Tell()<Count*28) return false;
            auto& B=Buildings.AddDefaulted_GetRef();
            B.Label=ANSI_TO_TCHAR(Name);
            B.Rotation=FRotator(0,Yaw,0).Quaternion();
            B.Kind=Kind;
            B.Style=Style;
            B.Stops.Reserve(Count);
            for (int32 J=0;J<Count;++J)
            {
                float X,Y,Z,D,W,H;
                int32 Floor;
                File << Floor << X << Y << Z << D << W << H;
                if (FVector(X,Y,Z).ContainsNaN() || FVector(X,Y,Z).GetAbsMax()>500000 ||
                    !FMath::IsFinite(D+W+H) || FMath::Max3(D,W,H)>20000 ||
                    D<300 || W<300 || H<205 || Floor<1 || (J==0 && Floor!=1)) return false;
                if (!J) B.Seed=FMath::FloorToInt32(FMath::Abs(X)*.71+FMath::Abs(Y)*3.91);
                const auto& S=B.Stops.Add_GetRef({Floor,FVector(X,Y,Z),D,W,H});
                const double Radius=J==0 && !B.Stairs()?1700. : .5*FMath::Sqrt(D*D+W*W)+770.;
                const FIntPoint Low=Tile(S.Base-FVector(Radius)),High=Tile(S.Base+FVector(Radius));
                const int32 Id=Addresses.Add({int32(I),J});
                for (int32 A=Low.X;A<=High.X;++A)
                    for (int32 C=Low.Y;C<=High.Y;++C) Grid.FindOrAdd(FIntPoint(A,C)).Add(Id);
            }
        }
        return !File.IsError() && File.AtEnd() && uint32(Addresses.Num())==Total;
    }

    bool InRange(int32 Id,const FVector& P,bool Keep) const
    {
        const auto& Loc=Addresses[Id];
        const auto& B=Buildings[Loc.Building];
        const auto& S=B.Stops[Loc.Index];
        const FVector V=B.Rotation.UnrotateVector(P-S.Base);
        const double Slack=Keep ? 230. : 0.;
        if (!Loc.Index && !B.Stairs())
            return FMath::Abs(V.Z)<480+Slack && V.SizeSquared2D()<FMath::Square(1340.+Slack);
        // Load the next landing before the player reaches the half turn.
        // For lifts, build the selected destination synchronously before travel.
        const double Reach=B.Stairs()?455.:125.;
        const double Margin=B.Stairs()?440.:125.;
        return V.Z>=-Reach-Slack && V.Z<=S.Height+Reach+Slack &&
               FMath::Abs(V.X)<S.Depth*.5+Margin+Slack && FMath::Abs(V.Y)<S.Width*.5+Margin+Slack;
    }

    AActor* Ensure(UWorld* World,int32 Id)
    {
        if (auto* Existing=Live.FindRef(Id).Get()) return Existing;
        const auto& Loc=Addresses[Id];
        AActor* Floor=Storeys::Assemble(World,Buildings[Loc.Building],Loc.Index);
        if (Floor) Live.Add(Id,Floor);
        return Floor;
    }

    void Stream(UWorld* World,const FVector& P)
    {
        if (Placed && FVector::DistSquared(P,Last)<3600.) return;
        Placed=true;
        Last=P;
        if (const auto* Nearby=Grid.Find(Tile(P)))
            for (int32 Id:*Nearby) if (InRange(Id,P,false)) Ensure(World,Id);
        for (auto It=Live.CreateIterator();It;++It)
            if (!It.Value().IsValid() || !InRange(It.Key(),P,true))
            {
                if (auto* Actor=It.Value().Get()) Actor->Destroy();
                It.RemoveCurrent();
            }
    }

    int32 Find(const APawn* Pawn,bool AllowStairs=false) const
    {
        if (!IsValid(Pawn)) return INDEX_NONE;
        const FVector P=Foot(Pawn);
        double Nearest=DBL_MAX;
        int32 Result=INDEX_NONE;
        for (const auto& Pair:Live)
        {
            const auto& Loc=Addresses[Pair.Key];
            const auto& B=Buildings[Loc.Building];
            if (B.Stairs() && !AllowStairs) continue;
            const auto& S=B.Stops[Loc.Index];
            const FVector Delta=B.Rotation.UnrotateVector(P-S.Base);
            if (B.Stairs())
            {
                if (Delta.X < -430 || Delta.X>256 || FMath::Abs(Delta.Y)>142 ||
                    Delta.Z < -14 || Delta.Z >= S.Height+12) continue;
            }
            else if (FMath::Abs(Delta.Z)>48 || Delta.SizeSquared2D()>FMath::Square(125.)) continue;
            if (Delta.SizeSquared()<Nearest)
            {
                Nearest=Delta.SizeSquared();
                Result=Pair.Key;
            }
        }
        return Result;
    }
};

// Only guide an existing chase. Live contains the nearby streamed floors,
// so this cannot create stairs in a lift shaft or request a distant floor.
bool UCityStoreys::StairTarget(const FVector& Here,const APawn* Player,FVector& Target) const
{
    if (!Scene || !Player) return false;
    const FVector Goal=Foot(Player);
    for (const auto& Pair:Scene->Live)
    {
        const auto& Address=Scene->Addresses[Pair.Key];
        const auto& B=Scene->Buildings[Address.Building];
        if (!B.Stairs() || !B.Stops.IsValidIndex(Address.Index+1) || !Pair.Value.IsValid()) continue;
        const auto& S=B.Stops[Address.Index];
        const double H=B.Stops[Address.Index+1].Base.Z-S.Base.Z;
        const FVector A=B.Rotation.UnrotateVector(Here-S.Base);
        if (A.Z < -18. || A.Z>H+18. || A.X < -S.Depth*.5 || A.X>249. || FMath::Abs(A.Y)>235.) continue;
        if (A.X>=-125. && ((A.Y>0. && A.Z<H*.5-24.) || (A.Y<0. && A.Z>H*.5+24.))) continue;
        const FVector P=B.Rotation.UnrotateVector(Goal-S.Base);
        if (FMath::Abs(P.X)>S.Depth*.5+100. || FMath::Abs(P.Y)>S.Width*.5+100.) continue;

        // StoreyShell's parallel ramps run from x=-120 to 134. A capsule
        // can change lanes only out in the hall or past the central wall.
        // Parameterise the route from 0 (low hall) to 3 (upper hall).
        auto Progress=[H](const FVector& V)
        {
            if (V.Z < -18.) return 0.;
            if (V.Z > H+18.) return 3.;
            if (V.X < -125. || FMath::Abs(V.Y)>119. || (V.Y>0. && V.Z<H*.5-24.) ||
                (V.Y<0. && V.Z>H*.5+24.)) return V.Z<H*.5 ? 0. : 3.;
            if (V.X>=134.) return 1.+FMath::Clamp((V.Y+60.)/120.,0.,1.);
            const double T=FMath::Clamp((V.X+125.)/259.,0.,1.);
            return V.Y<0. ? T : 3.-T;
        };
        const double From=Progress(A), To=Progress(P);
        if (FMath::Abs(From-To)<.001) continue;
        // Leave a close encounter on the same run to normal sight and reach
        // checks. A target on the other side of the spine still needs a turn.
        if (A.Y*P.Y>0. && FMath::Abs(A.Z-P.Z)<80. && FVector::DistSquared2D(A,P)<145.*145.) continue;
        const double Direction=To>From ? 1. : -1.;
        // Mirror left/right for a descent. Steer to the centre of the
        // landing before advancing to the other run, even at runner speed.
        const double Y=A.Y*Direction;
        const bool bStart=Direction>0 ? From==0. : From==3.;
        FVector Aim;
        if (bStart && (FMath::Abs(Y+60.)>15. || A.X < -220.))
            Aim=FVector(-195.,-60.*Direction,Direction>0 ? 0. : H);
        else if (Y<-35. && A.X<184.)
            Aim=FVector(193.,-60.*Direction,H*.5);
        else if (A.X>=134. && Y<48.)
            Aim=FVector(193.,60.*Direction,H*.5);
        else
            Aim=FVector(-195.,60.*Direction,Direction>0 ? H : 0.);
        Target=S.Base+B.Rotation.RotateVector(Aim);
        return true;
    }
    return false;
}

void UCityStoreys::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (InWorld.IsGameWorld() && UGameplayStatics::GetCurrentLevelName(&InWorld,true)==TEXT("Main"))
    {
        Scene=MakeShared<FCityInteriorScene>();
        if (!Scene->Read())
        {
            UE_LOG(LogTemp,Error,TEXT("Missing or invalid Storeys.bin"));
            Scene.Reset();
        }
        else UE_LOG(LogTemp,Display,TEXT("CITY_STOREYS buildings=%d stops=%d"),
            Scene->Buildings.Num(),Scene->Addresses.Num());
    }
}

void UCityStoreys::Deinitialize()
{
    Scene.Reset();
    Super::Deinitialize();
}

TStatId UCityStoreys::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UCityStoreys,STATGROUP_Tickables);
}

void UCityStoreys::Tick(float Seconds)
{
    if (Scene)
        if (const auto* PC=GetWorld()->GetFirstPlayerController())
            if (const APawn* Pawn=PC->GetPawn()) Scene->Stream(GetWorld(),Foot(Pawn));
}

bool UCityStoreys::Panel(const APawn* Pawn,FString& Name,TArray<FString>& Stops,int32& Here) const
{
    const int32 Id=Scene?Scene->Find(Pawn):INDEX_NONE;
    if (Id==INDEX_NONE) return false;
    const auto& Loc=Scene->Addresses[Id];
    const auto& B=Scene->Buildings[Loc.Building];
    Here=Loc.Index;
    Name=B.Label;
    Stops.Reset();
    for (int32 I=0;I<B.Stops.Num();++I) Stops.Add(B.Deck(I));
    return true;
}

FString UCityStoreys::Hint(const APawn* Pawn) const
{
    const int32 Id=Scene?Scene->Find(Pawn,true):INDEX_NONE;
    if (Id==INDEX_NONE) return FString();
    const auto& Loc=Scene->Addresses[Id];
    const auto& B=Scene->Buildings[Loc.Building];
    return FString::Printf(TEXT("%s   ·   %s   /   %02dF     %s"),*B.Label,*B.Deck(Loc.Index),
        B.Stops.Last().Floor,B.Stairs()?TEXT("楼梯"):TEXT("[E]  电梯选层"));
}

bool UCityStoreys::Ride(ACharacter* Character,int32 Index)
{
    const int32 Id=Scene?Scene->Find(Character):INDEX_NONE;
    if (Id==INDEX_NONE) return false;
    const auto& Loc=Scene->Addresses[Id];
    const auto& B=Scene->Buildings[Loc.Building];
    if (!B.Stops.IsValidIndex(Index)) return false;
    if (Index==Loc.Index) return true;
    if (!Scene->Ensure(GetWorld(),Id-Loc.Index+Index)) return false;
    const auto& Stop=B.Stops[Index];
    const FVector Dest=Stop.Base+FVector(0,0,Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+4);
    const FRotator Facing=(B.Rotation*FRotator(0,180,0).Quaternion()).Rotator();
    if (!Character->TeleportTo(Dest,Facing)) return false;
    Character->GetCharacterMovement()->StopMovementImmediately();
    // The farm camera uses absolute rotation in field view. Turn both
    // the character and that camera away from the doors on arrival.
    if (auto* Arm=Character->FindComponentByClass<USpringArmComponent>())
        Arm->SetWorldRotation(FRotator(-7,Facing.Yaw,0));
    if (auto* PC=Cast<APlayerController>(Character->GetController()))
    {
        PC->SetControlRotation(Facing);
        if (PC->PlayerCameraManager)
            PC->PlayerCameraManager->StartCameraFade(1,0,.38f,FLinearColor::Black,false,false);
    }
    Scene->Stream(GetWorld(),Foot(Character));
    return true;
}
