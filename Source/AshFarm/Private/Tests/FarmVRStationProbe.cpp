#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "FarmVRRig.h"
#include "FarmVRPanel.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "ExpeditionLoadout.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "MotionControllerComponent.h"
#include "Widgets/SWidget.h"

// Tools/VR/verify_stations.py runs in a dedicated flat editor. Drive the real
// 3D widget using a synthetic aim pose. Never register a simulated XR device.
struct FFarmVRStationProbe
{
    static TSharedPtr<SWidget> Find(const TSharedRef<SWidget>& Root, FName Tag)
    {
        if (!Root->GetVisibility().IsVisible()) return {};
        if (Root->GetTag() == Tag) return Root;
        FChildren* Children = Root->GetChildren();
        for (int32 I=0; Children && I<Children->Num(); ++I)
            if (auto Button = Find(Children->GetChildAt(I),Tag)) return Button;
        return {};
    }

    static void Run(const TArray<FString>& Args, UWorld* World)
    {
        if (!World || World->WorldType != EWorldType::PIE || Args.IsEmpty() ||
            !FParse::Param(FCommandLine::Get(),TEXT("FarmVRProbe"))) return;
        auto* PC = Cast<AFarmPlayerController>(World->GetFirstPlayerController());
        auto* Body = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
        if (!Body || !PC->GetLocalPlayer() || PC->IsFarmVR() || UFarmVRRig::StereoActive(*PC)) return;
        auto* Rig = Body->FindComponentByClass<UFarmVRRig>();
        if (Args[0]=="Start" && !Rig)
        {
            Rig = NewObject<UFarmVRRig>(Body);
            Rig->Start(*PC,*Body);
            Rig->InstallStationSigns();
            Rig->Eyes->bLockToHmd = false;
            Rig->Eyes->SetRelativeLocation(FVector(0,0,164));
            Rig->bFocused = true;
        }
        if (!Rig || !Rig->Panel) return;
        TGuardValue<TObjectPtr<UFarmVRRig>> Active(PC->VRRig, Rig);
        TGuardValue<TObjectPtr<UFarmTerminal>> NoDesktopUI(PC->Terminal, nullptr);
        if (Args[0]=="Stop") { PC->RemoveInjury(); PC->RemoveArrival(); Rig->Shutdown(); return; }
        if (Args[0]=="Injury")
        {
            PC->TickInjury();
            PC->UpdateCameraManager(1.f/60.f);
            return;
        }
        if (Args[0]=="LoseFocus")
        {
            TGuardValue<bool> Lost(Rig->bFocused,false);
            Rig->HandleTouch(.016f,FFarmTouchInput{},false);
            return;
        }
        if (Args[0]=="Arrival")
        {
            if (Args.Num()==2 && Args[1]=="Start") PC->StartArrival();
            if (PC->Arrival) PC->TickArrival();
            PC->UpdateCameraManager(1.f/60.f);
            return;
        }
        if (Args[0]=="Hands" && Args.Num()==3)
        {
            TGuardValue<bool> Tracked(Rig->bProbeHandTracked,true);
            FFarmTouchInput Touch;
            Touch.bLeft=Touch.bRight=Touch.bAim=true;
            Touch.LeftGrip=Args[1]=="Vitals" ? .84f : 0.f;
            Touch.RightGrip=Args[1]=="Aim" ? .84f : 0.f;
            const bool bBlast = Args[1]=="Blast";
            Touch.Trigger=Args[1]=="Fire" || bBlast ? .9f : 0.f;
            Touch.A=Args[1]=="A";
            Touch.X=Args[1]=="X";
            Touch.Reload=Args[1]=="Reload";
            Rig->Eyes->SetRelativeRotation(FRotator(bBlast ? -23 : -5,0,0));
            const auto Eye=Rig->Eyes->GetComponentTransform();
            Rig->Left->SetWorldTransform(FTransform(FRotator(6,16,-23),FVector(42,-19,-19))*Eye);
            Rig->Right->SetWorldTransform(FTransform(FRotator(6,-16,23),FVector(42,19,-19))*Eye);
            Rig->Aim->SetWorldTransform(FTransform(FRotator(0,-6,0),FVector(42,19,-19))*Eye);
            const int32 Count=FMath::Clamp(FCString::Atoi(*Args[2]),1,120);
            for (int32 I=0; I<Count; ++I)
            {
                Rig->HandleTouch(1.f/60.f,Touch,false);
                Touch.A=Touch.X=Touch.Reload=false;
            }
            if (bBlast)
            {
                // Take a deterministic sample of a real ground impact in Main.
                auto* Kit = PC->GetExpeditionLoadout();
                for (int32 I=0; I<24 && Kit->HasRocketInFlight(); ++I)
                    Kit->TickComponent(.01f,LEVELTICK_All,&Kit->PrimaryComponentTick);
                Kit->TickComponent(.135f,LEVELTICK_All,&Kit->PrimaryComponentTick);
            }
            PC->UpdateCameraManager(1.f/60.f);
            return;
        }
        if (Args[0]=="Face" && Args.Num()==2)
        {
            FFarmTouchInput Input;
            Input.bRight=true;
            Input.A=Args[1]=="A";
            Input.B=Args[1]=="B";
            Rig->HandleTouch(1.f/60.f,Input,false);
            return;
        }
        if (Args[0]=="Travel" && Args.Num()==2)
        {
            // In a flat PIE viewport the desktop controller would take over
            // the camera on the next tick. The test pauses it between samples.
            FFarmTouchInput Input;
            Input.bLeft = true;
            Input.X = Args[1]=="X";
            Input.Y = Args[1]=="Y";
            Input.LeftGrip = Args[1]=="Grip" ? .85f : 0.f;
            Input.LeftTrigger = Args[1]=="Trigger" ? .85f : 0.f;
            Rig->HandleTouch(1.f/60.f,Input,false);
            Rig->UpdateHands(false,false);
            PC->UpdateCameraManager(1.f/60.f);
            return;
        }
        if (Args[0]=="Close" || Args[0]=="Inventory")
        {
            const bool bWantPanel = Args[0]=="Inventory";
            if (Rig->bOpen == bWantPanel) return;
            FFarmTouchInput Input;
            Input.bRight = Input.bAim = true;
            Rig->HandleTouch(.01f, Input, false);
            for (float Grip : {.8f,.9f,.45f,.1f})
            {
                Input.RightGrip = Grip;
                Rig->HandleTouch(.01f, Input, false);
                if (Rig->bOpen != bWantPanel)
                {
                    UE_LOG(LogTemp,Error,TEXT("VR probe right grip failed to toggle exactly once"));
                    break;
                }
            }
            return;
        }
        if (Args[0]=="Open" || (Args[0]=="Inspect" && Args.Num()==4))
        {
            Rig->SetPanel(false);
            const FVector Eye = Rig->Eyes->GetComponentLocation();
            FRotator Pointing(-8,0,0);
            if (Args[0]=="Inspect")
            {
                const FVector Target(FCString::Atod(*Args[1]),FCString::Atod(*Args[2]),FCString::Atod(*Args[3]));
                Pointing = (Target-Eye).Rotation();
            }
            Rig->Eyes->SetWorldRotation(FRotator(-8,Pointing.Yaw,0));
            Rig->Aim->SetWorldLocationAndRotation(Eye+Pointing.Vector()*25.,Pointing);
            FFarmTouchInput Touch;
            Touch.bRight=Touch.bAim=true;
            Rig->Right->SetWorldLocation(Eye+Pointing.Vector()*25.);
            TGuardValue<bool> Tracked(Rig->bProbeHandTracked, true);
            for (float Squeeze : {0.f,.9f,.9f,0.f})
            {
                Touch.Trigger=Squeeze;
                Rig->HandleTouch(.016f,Touch,false);
            }
            // A viewer turns slightly to see both the clinician and the panel.
            if (Rig->Panel->VisitingClinic()) Rig->Eyes->SetWorldRotation(FRotator(-8,17,0));
        }
        if (Args[0]=="Press" && Args.Num()==2 && Rig->bOpen)
        {
            auto Key = Find(Rig->Panel->TakeWidget(),FName(*Args[1]));
            if (!Key)
            {
                UE_LOG(LogTemp,Error,TEXT("VR probe missing button %s"),*Args[1]);
                return;
            }
            const FGeometry& Geometry = Key->GetCachedGeometry();
            const FVector2D Pixel = Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5f);
            const FVector2D Half = Rig->Screen->GetDrawSize()*.5;
            const FVector Point = Rig->Screen->GetComponentTransform().TransformPosition(
                FVector(0,Half.X-Pixel.X,Half.Y-Pixel.Y));
            const FVector Eye = Rig->Eyes->GetComponentLocation();
            const FVector Direction = (Point-Eye).GetSafeNormal();
            Rig->Aim->SetWorldLocationAndRotation(Eye+Direction*25.,Direction.Rotation());
            Rig->UpdateRay(true,true,false);
            Rig->UpdateRay(true,false,true);
            if (Rig->Panel->TravelRequested()) Rig->AdvanceTransfer(0.f);
        }
        if (Args[0]=="Arrive" && Rig->Panel->TravelRequested()) Rig->AdvanceTransfer(.2f);
    }
};

static FAutoConsoleCommandWithWorldAndArgs FarmVRStationProbeCommand(
    TEXT("AshFarm.VRProbe"),TEXT("Exercise the PCVR station panel in a dedicated -FarmVRProbe PIE test."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FFarmVRStationProbe::Run));

#endif
