#include "NPCWork.h"
#include "Farmstead.h"
#include "SeedLab.h"
#include "Camera/CameraTypes.h"
#include "PlantBed.h"
#include "PlantBase.h"
#include "FarmGameMode.h"
#include "FarmDisaster.h"
#include "FarmBuildingSubsystem.h"
#include "GreenhouseCoverComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"

bool APlantBed::AcceptsWork(FName K) const
{
    if (K=="Repair") return GetDurability()<100.f;
    if (K=="Irrigate") return NeedsWater();
    if (K=="Upgrade") return IsOperational() && !FindComponentByClass<UGreenhouseCoverComponent>();
    if (K=="Collect") return CurrentPlant && CurrentPlant->IsMature();
    return !CurrentPlant && (K=="Carrot" || K=="Cabbage" || ASeedLab::Unlocked(GetWorld(),K));
}

AFieldWorker::AFieldWorker()
{
    PrimaryActorTick.bCanEverTick=true;
    AIControllerClass=AFieldAI::StaticClass();
    AutoPossessAI=EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationYaw=false;
    GetCapsuleComponent()->InitCapsuleSize(29,84);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    GetCharacterMovement()->MaxWalkSpeed=188;
    GetCharacterMovement()->bOrientRotationToMovement=true;
    GetCharacterMovement()->RotationRate=FRotator(0,500,0);
    Body=CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Farmer"));
    Body->SetupAttachment(GetRootComponent());
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Work=CreateDefaultSubobject<UFieldWork>(TEXT("Work"));
}

void AFieldWorker::CalcCamera(float DeltaTime,FMinimalViewInfo& View)
{
    View.Location=GetActorLocation()+FVector(285,-240,225);
    View.Rotation=(GetActorLocation()-View.Location).Rotation();
    View.FOV=54;
}

void AFieldWorker::Prepare(int32 Index)
{
    Number=Index;
    Work->Home=GetActorLocation()-FVector(0,0,84);
    const TCHAR* Asset=Index==1?TEXT("/Game/0_/Workers/SK_Field_Male.SK_Field_Male"):
        TEXT("/Game/0_/Workers/SK_Field_Female.SK_Field_Female");
    auto* MeshAsset=LoadObject<USkeletalMesh>(nullptr,Asset);
    if (!MeshAsset) return;
    Body->SetSkinnedAssetAndUpdate(MeshAsset);
    const auto& Ref=MeshAsset->GetRefSkeleton();
    TArray<FTransform> Pose=Ref.GetRefBonePose();
    for (int32 I=0; I<Pose.Num(); ++I)
    {
        int32 Parent=Ref.GetParentIndex(I);
        if (Parent!=INDEX_NONE) Pose[I]*=Pose[Parent];
        Rest.Add(Ref.GetBoneName(I),Pose[I]);
    }
    auto Pos=[this](FName Name){return Rest.FindRef(Name).GetLocation();};
    const FVector Feet=(Pos("Foot_L")+Pos("Foot_R"))*.5;
    const FVector Up=(Pos("head")-Feet).GetSafeNormal();
    const FVector Toe=Pos("ball_l")-Pos("Foot_L");
    const FQuat Align=FRotationMatrix::MakeFromZX(Up,Toe).ToQuat().Inverse();
    const float Scale=138.f/FMath::Max(1.f,float(FVector::Dist(Pos("head"),Feet)));
    Body->SetRelativeTransform(FTransform(Align,FVector(0,0,-74)-Align.RotateVector(Feet)*Scale,FVector(Scale)));
    UE_LOG(LogTemp,Display,TEXT("Greyline worker %d ready at %s scale %.2f"),Index,*Work->Home.ToString(),Scale);
}

void AFieldWorker::Animate(float Delta)
{
    if (Rest.IsEmpty()) return;
    const float Speed=GetVelocity().Size2D();
    const bool Working=Work->Phase=="Work";
    if (bAtRestPose && !Working && Speed<.01f) return;
    Cycle+=Delta*Speed/22.f;
    Walking=FMath::FInterpTo(Walking,FMath::Min(1.f,Speed/160.f),Delta,10);
    Lean=FMath::FInterpTo(Lean,Working?1.f:0.f,Delta,7);
    bAtRestPose=!Working && Speed<.01f && Walking<.001f && Lean<.001f;
    if (bAtRestPose) Walking=Lean=0;
    const auto Align=Body->GetRelativeRotation().Quaternion();
    auto Swing=[&](FName Joint,FName Child,FVector Direction)
    {
        const FTransform* T=Rest.Find(Joint);
        const FTransform* C=Rest.Find(Child);
        if (!T || !C) return;
        const auto Start=(C->GetLocation()-T->GetLocation()).GetSafeNormal();
        const auto To=Align.UnrotateVector(Direction.GetSafeNormal());
        Body->SetBoneRotationByName(Joint,(FQuat::FindBetweenNormals(Start,To)*T->GetRotation()).Rotator(),EBoneSpaces::ComponentSpace);
    };
    float Reach=Lean*(.8f+.22f*FMath::Sin(Work->Elapsed*6));
    Swing("spine_01","spine_02",FVector(Reach*.55,0,1));
    for (int Side:{-1,1})
    {
        const bool L=Side<0;
        float Stride=Side*Walking*FMath::Sin(Cycle)*.53f;
        float Flex=FMath::Max(0.f,Side*Walking*FMath::Cos(Cycle))*.6f;
        Swing(L?"Thigh_L":"Thigh_R",L?"calf_l":"calf_r",FVector(Stride+Flex*.5,Side*.04,-1));
        Swing(L?"calf_l":"calf_r",L?"Foot_L":"Foot_R",FVector(Stride-Flex,0,-1));
        Swing(L?"UpperArm_L":"UpperArm_R",L?"lowerarm_l":"lowerarm_r",FVector(-Stride*.7+Reach,Side*.18,-1));
        Swing(L?"lowerarm_l":"lowerarm_r",L?"Hand_L":"Hand_R",FVector(.24-Stride*.65+Reach,0,-1+Lean*.55));
    }
}

void AFieldWorker::Tick(float Delta)
{
    Super::Tick(Delta);
    if (Number) { Work->Step(Delta); Animate(Delta); }
}

void AFieldWorker::EndPlay(const EEndPlayReason::Type Reason)
{
    auto* D=GetWorld()->GetSubsystem<UFarmDispatch>();
    if (D && !D->bClosing && Work->Job) D->Cancel(Work->Job);
    Super::EndPlay(Reason);
}

bool AFieldAI::Approach(FVector Point)
{
    return MoveToLocation(Point,24.f,false,true,true,false,nullptr,false)!=EPathFollowingRequestResult::Failed;
}

bool UFieldWork::Move(FVector Center,FVector Extent,FName Next)
{
    auto* Pawn=CastChecked<AFieldWorker>(GetOwner());
    auto* AI=Cast<AFieldAI>(Pawn->GetController());
    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!AI || !Nav) return false;
    double Best=DBL_MAX;
    const FVector From=Pawn->GetActorLocation();
    for (FVector Dir:{FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(0,-1,0)})
    {
        FNavLocation Foot;
        FVector P=Center+Dir*(Extent+FVector(72));
        P.Z=Home.Z;
        if (!Nav->ProjectPointToNavigation(P,Foot,FVector(65,65,180))) continue;
        auto* Path=UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(),From,Foot.Location,Pawn);
        if (!Path || !Path->IsValid() || Path->IsPartial() || Path->GetPathLength()>=Best) continue;
        Best=Path->GetPathLength();
        Goal=Foot.Location;
    }
    if (Best==DBL_MAX || !AI->Approach(Goal)) return false;
    Elapsed=0;
    Phase=Next;
    return true;
}

void UFieldWork::Release()
{
    auto* Pawn=CastChecked<AFieldWorker>(GetOwner());
    Job=0;
    Elapsed=0;
    Phase="Idle";
    if (auto* AI=Cast<AFieldAI>(Pawn->GetController()))
    {
        AI->StopMovement();
        if (!Pawn->IsActorBeingDestroyed() && AI->Approach(Home)) Phase="Return";
    }
}

void UFieldWork::Step(float Delta)
{
    if (Phase=="Idle") return;
    auto* Pawn=CastChecked<AFieldWorker>(GetOwner());
    auto* AI=Cast<AFieldAI>(Pawn->GetController());
    auto* D=GetWorld()->GetSubsystem<UFarmDispatch>();
    if (!D || D->bClosing) return;
    Elapsed+=Delta;
    const bool Stopped=!AI || AI->GetMoveStatus()==EPathFollowingStatus::Idle;
    if (Phase=="Return")
    {
        if (Stopped || Elapsed>55)
        {
            if (AI) AI->StopMovement();
            Phase="Idle";
            D->Signal();
        }
        return;
    }
    auto* Order=D->Find(Job);
    if (!Order) { Release(); return; }
    auto* Bed=Order->Bed.Get();
    const FName Kind=Order->Kind;
    const bool Construction=Kind=="Shelter";
    if (!Construction && (!Bed || !Bed->AcceptsWork(Kind) ||
        ((Kind=="Collect" || Kind=="Irrigate") && Order->Crop.Get()!=Bed->CurrentPlant) ||
        (Kind=="Irrigate" && Order->Waterings!=Bed->GetWaterings())))
    {
        D->Finish(Job,TEXT("Target changed or unavailable"));
        return;
    }
    if (Phase=="ToSite")
    {
        if (FVector::Dist2D(Pawn->GetActorLocation(),Goal)<48)
        {
            if (AI) AI->StopMovement();
            const auto Center=Order->Site;
            Pawn->SetActorRotation(FRotator(0,(Center-Pawn->GetActorLocation()).Rotation().Yaw,0));
            Phase="Work";
            Elapsed=0;
            Duration=Construction?5.f:2.f;
            D->Signal();
        }
        else if ((Stopped && Elapsed>.7f) || Elapsed>65) D->Finish(Job,TEXT("Path blocked"));
        return;
    }
    if (Elapsed<Duration)
    {
        if (int32(Elapsed*4)!=int32((Elapsed-Delta)*4)) D->Signal();
        return;
    }
    if (FVector::Dist2D(Pawn->GetActorLocation(),Goal)>80 ||
        (Bed && FVector::Dist2D(Bed->GetActorLocation(),Order->Site)>40))
    {
        D->Finish(Job,TEXT("Station moved"));
        return;
    }
    auto* Buildings=GetWorld()->GetSubsystem<UFarmBuildingSubsystem>();
    // Keep the target reserved while the owning module publishes synchronous callbacks.
    Order->bSettling=true;
    bool Ok=false;
    if (Construction) Ok=Buildings && Buildings->Build("Shelter",Order->Site)!=nullptr;
    else if (Kind=="Repair")
    {
        auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
        Ok=Hazards && Hazards->Repair(Bed);
    }
    else if (Kind=="Upgrade") Ok=Buildings && Buildings->InstallGreenhouse(Bed);
    else if (Kind=="Collect") Ok=Bed->HarvestToWarehouse();
    // The player explicitly requested this bottle. Commit only on arrival,
    // after checking the original crop still needs water. Cancellation is free.
    else if (Kind=="Irrigate") Ok=Bed->WaterFromPack();
    else Ok=Bed->PlantSeed(Kind);
    D->Finish(Job,Ok?TEXT("Complete"):Kind=="Irrigate"?TEXT("Pack a bottle of water"):TEXT("Check stock, seeds or site"),Ok);
}

FString UFarmDispatch::Title(FName K)
{
    if (K=="Repair") return TEXT("Repair");
    if (K=="Irrigate") return TEXT("Water (-1 bottle)");
    if (K=="Collect") return TEXT("Harvest");
    for (const auto& Crop:ASeedLab::Crops)
        if (K==Crop.Row) return FString(TEXT("Sow "))+Crop.Name;
    if (K=="Carrot") return TEXT("Sow Carrot");
    if (K=="Cabbage") return TEXT("Sow Cabbage");
    if (K=="Upgrade") return TEXT("Greenhouse");
    return TEXT("Build shelter");
}

void UFarmDispatch::OnWorldBeginPlay(UWorld& W)
{
    Super::OnWorldBeginPlay(W);
    if (W.IsGameWorld())
        W.GetTimerManager().SetTimer(DispatchTimer,this,&UFarmDispatch::Schedule,.25f,true);
}
void UFarmDispatch::OnWorldEndPlay(UWorld& W)
{
    bClosing=true;
    W.GetTimerManager().ClearTimer(DispatchTimer);
    Queue.Reset();
    Changed.Clear();
    Super::OnWorldEndPlay(W);
}
void UFarmDispatch::StartCrew()
{
    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!Nav || !GetWorld()->GetAuthGameMode<AFarmGameMode>()) return;
    if (!bStartedNav)
    {
        bStartedNav=true;
        UE_LOG(LogTemp,Display,TEXT("Greyline checking navigation"));
        if (!Nav->IsNavigationBuildInProgress()) Nav->Build();
    }
    for (int32 i=Crew.Num();i<2;++i)
    {
        FNavLocation Point;
        if (!Nav->ProjectPointToNavigation(FVector(i==0?100:350,-725,0),Point,FVector(110,110,350)))
        {
            if (GetWorld()->TimeSeconds>2 && !bRetriedNav)
            {
                bRetriedNav=true;
                UE_LOG(LogTemp,Display,TEXT("Greyline rebuilding farm navigation"));
                Nav->Build();
            }
            return;
        }
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
        auto* Worker=GetWorld()->SpawnActor<AFieldWorker>(Point.Location+FVector(0,0,89),FRotator(0,90,0),Params);
        if (!Worker) return;
        Worker->Prepare(i+1);
        Crew.Add(Worker);
        Signal();
    }
}

FWorkOrder* UFarmDispatch::Find(int32 Id)
{
    return Queue.FindByPredicate([Id](const auto& O){return O.Id==Id;});
}

int32 UFarmDispatch::Submit(FName Kind,APlantBed* Bed,FVector Site)
{
    auto* Mode=GetWorld()->GetAuthGameMode<AFarmGameMode>();
    if (bClosing || !Mode || !Mode->GetRate() || Queue.Num()>=24) return 0;
    if (Kind=="Shelter")
    {
        Bed=nullptr;
        auto* Buildings=GetWorld()->GetSubsystem<UFarmBuildingSubsystem>();
        if (!Buildings || !Buildings->CanBuild(Kind,Site)) return 0;
    }
    else
    {
        if (!IsValid(Bed) || Bed->GetWorld()!=GetWorld() || !Bed->AcceptsWork(Kind)) return 0;
        Site=Bed->GetActorLocation();
    }
    for (const auto& O:Queue)
    {
        if (Bed && O.Bed.Get()==Bed) return 0;
        if (!Bed && O.Kind=="Shelter" && FMath::Abs(Site.X-O.Site.X)<340 && FMath::Abs(Site.Y-O.Site.Y)<340) return 0;
    }
    auto& O=Queue.AddDefaulted_GetRef();
    O.Id=NextId++;
    O.Kind=Kind;
    O.Bed=Bed;
    if (Bed)
    {
        O.Crop=Bed->CurrentPlant;
        O.Waterings=Bed->GetWaterings();
    }
    O.Site=Site;
    int32 Id=O.Id;
    Last=FString::Printf(TEXT("#%02d   %s   /   Queued"),Id,*Title(Kind));
    Signal();
    return Id;
}

bool UFarmDispatch::Cancel(int32 Id)
{
    auto* O=Find(Id);
    if (!O || O->bSettling) return false;
    Finish(Id,TEXT("Canceled"));
    return true;
}

void UFarmDispatch::Finish(int32 Id,const FString& Result,bool bSuccess)
{
    auto* O=Find(Id);
    if (!O) return;
    if (auto* Worker=O->Assigned.Get()) Worker->Work->Release();
    Last=FString::Printf(TEXT("#%02d   %s   /   %s"),Id,*Title(O->Kind),*Result);
    UE_LOG(LogTemp,Display,TEXT("Greyline %s"),*Last);
    Queue.RemoveAll([Id](const auto& Entry){return Entry.Id==Id;});
    if (bSuccess)
        if (auto* Mode=GetWorld()->GetAuthGameMode<AFarmGameMode>()) Mode->Record(0,0,1);
    Signal();
}

void UFarmDispatch::Signal() { Changed.Broadcast(); }

void UFarmDispatch::Schedule()
{
    if (Crew.Num()<2) StartCrew();
    if (Crew.IsEmpty() && GetWorld()->TimeSeconds>20 && Queue.Num())
    {
        Finish(Queue[0].Id,TEXT("Navigation pending"));
        return;
    }
    TArray<int32> Invalid;
    for (const auto& O:Queue)
        if ((O.Kind!="Shelter" && !O.Bed.IsValid()) || O.Assigned.IsStale()) Invalid.Add(O.Id);
    for (auto Id:Invalid) Finish(Id,TEXT("Worker or site lost"));
    for (auto Weak:Crew)
    {
        auto* Worker=Weak.Get();
        if (!Worker || Worker->Work->Phase!="Idle") continue;
        auto* O=Queue.FindByPredicate([](const auto& Entry){return !Entry.Assigned.IsValid();});
        if (!O) break;
        O->Assigned=Worker;
        auto* Task=Worker->Work.Get();
        Task->Job=O->Id;
        const bool Started=Task->Move(O->Site,O->Kind=="Shelter"?FVector(170,170,0):Farmstead::WorkingExtent(O->Bed.Get()),"ToSite");
        if (!Started) Finish(Task->Job,TEXT("No route to site"));
        else
        {
            Last=FString::Printf(TEXT("W-%02d    /    Took #%02d    %s"),Worker->Number,O->Id,*Title(O->Kind));
            Signal();
        }
    }
}
