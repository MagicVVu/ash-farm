#include "FarmTerminal.h"
#include "ItemFoley.h"
#include "CityStoreys.h"
#include "FarmGate.h"
#include "Farmstead.h"
#include "ExpeditionLoadout.h"
#include "NightWatch.h"
#include "FieldLedger.h"
#include "GreylineRover.h"
#include "EclipseBasin.h"
#include "SeedLab.h"
#include "GreylineConsole.h"
#include "BasinAnimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "FarmSeason.h"
#include "FarmGameMode.h"
#include "FarmBuilding.h"
#include "FarmDisaster.h"
#include "TradeStation.h"
#include "FarmBuildingSubsystem.h"
#include "AshFarmInventorySubsystem.h"
#include "FarmPlayerController.h"
#include "PlantBed.h"
#include "PlantBase.h"
#include "HandPump.h"
#include "GreenhouseCoverComponent.h"
#include "Components/NativeWidgetHost.h"
#include "EngineUtils.h"
#if WITH_EDITOR
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"
#include "ImageUtils.h"
#endif
#include "TimerManager.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateColorBrush.h"

namespace Greyline
{
    FName FieldTab(const ABasinAnimal& Resident)
    {
        return Resident.IsMonster() ? "FieldBeasts" : Resident.IsAirborne() ? "FieldAir" : "FieldLand";
    }

    const TCHAR* HazardTitle(FName Type)
    {
        if (Type=="AcidRain") return TEXT("Acid Rain");
        if (Type=="Sandstorm") return TEXT("Sandstorm");
        if (Type=="Radiation") return TEXT("Radiation");
        return TEXT("None");
    }
}

void UFarmTerminal::NativeConstruct()
{
    Super::NativeConstruct();
    SetIsFocusable(true);
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    ConsoleSurface->SetContent(SAssignNew(Surface,SOverlay).Visibility(EVisibility::SelfHitTestInvisible));
    Bind(true);
    if (auto* D=GetWorld()->GetSubsystem<UFarmDispatch>())
        D->Changed.AddWeakLambda(this,[this,D,LastCount=D->Count()]() mutable
        {
            // Only the crew page shows individual progress. The farm HUD shows
            // queue length, and the exploration HUD has no dispatch panel.
            const bool bCountChanged=LastCount!=D->Count();
            LastCount=D->Count();
            if (Page=="Crew") RefreshFromEvent();
            else if (bCountChanged && !Modal())
            {
                const auto* PC=GetOwningPlayer<AFarmPlayerController>();
                if (!Page.IsNone() || (PC && !PC->Exploring())) RefreshFromEvent();
            }
        });
    if (auto* S=GetWorld()->GetGameState<AFarmSeason>()) S->Changed.AddUObject(this,&UFarmTerminal::SyncSeason);
    Refresh();
}

void UFarmTerminal::NativeDestruct()
{
    if (Page=="Observe")
    {
        DetachObserved(true);
        Page=NAME_None;
    }
    Bind(false);
    if (GetWorld())
        if (auto* D=GetWorld()->GetSubsystem<UFarmDispatch>()) D->Changed.RemoveAll(this);
    if (GetWorld())
        if (auto* S=GetWorld()->GetGameState<AFarmSeason>()) S->Changed.RemoveAll(this);
    if (auto* Bed=Cast<APlantBed>(Target.Get())) Bed->OnDisplayChanged.RemoveAll(this);
    if (Target.IsValid()) Target->OnDestroyed.RemoveDynamic(this,&UFarmTerminal::Lost);
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(Dismiss);
        GetWorld()->GetTimerManager().ClearTimer(DeferredRefresh);
        GetWorld()->GetTimerManager().ClearTimer(WarningTimer);
    }
    Surface.Reset();
    Super::NativeDestruct();
}

void UFarmTerminal::Bind(bool bEnable)
{
    auto* Bus = GetWorld() ? GetWorld()->GetSubsystem<UFarmEventSubsystem>() : nullptr;
    if (!Bus) return;
    using namespace FarmEvents;
    for (auto Tag : {CropMatured(),PumpWaterChanged(),PumpWaterLow(),PumpDurabilityChanged(),PumpDurabilityLow(),
                     PumpBroken(),StockChanged(),StockLow(),CapacityChanged(),
                     DisasterStarted(),DisasterEnded(),FacilityDurabilityChanged()})
        if (auto* C = Bus->GetChannel(Tag))
        {
            if (bEnable) C->OnEvent.AddUniqueDynamic(this,&UFarmTerminal::OnChange);
            else C->OnEvent.RemoveDynamic(this,&UFarmTerminal::OnChange);
        }
}

void UFarmTerminal::RefreshFromEvent()
{
    // A stock or weather update must not reset the reader's scroll position.
    if (!Surface || !GetWorld() || Page=="Help") return;
    // Keep the pressed Slate button alive through mouse-up, even at 4x speed.
    // Reuse one timer for all progress, inventory and durability notifications.
    if (FSlateApplication::Get().GetPressedMouseButtons().Num())
    {
        GetWorld()->GetTimerManager().SetTimer(DeferredRefresh,this,&UFarmTerminal::RefreshFromEvent,.033f,false);
        return;
    }
    Refresh();
}

void UFarmTerminal::OnChange(const FFarmEvent& E)
{
    using namespace FarmEvents;
    if (E.Tag==DisasterStarted() || E.Tag==DisasterEnded())
        Notify(FString::Printf(TEXT("%s%s"), Greyline::HazardTitle(E.ItemId),
            E.Tag==DisasterStarted()?TEXT(" incoming. Check durability."):TEXT(" over. Repair damage with materials.")));
    else if (E.Tag==FacilityDurabilityChanged())
    {
        if (Page=="Defense" || E.Source==Target.Get() || Page=="Crew") RefreshFromEvent();
    }
    else if (E.Tag==CropMatured()) Notify(FString::Printf(TEXT("Ready to harvest    /    Bed %02d"),E.BedId));
    else if (E.Tag==PumpBroken()) Notify(TEXT("Pump broken    /    Stop drawing water"));
    else if (E.Tag==PumpWaterLow()) Notify(TEXT("Low water    /    Refill the well"));
    else if (E.Tag==PumpDurabilityLow()) Notify(TEXT("Pump durability low"));
    else if (E.Tag==StockLow())
    {
        const auto* Stock=GetGameInstance()?GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>():nullptr;
        const FString Name=Stock?Stock->ResourceLabel(E.ItemId):E.ItemId.ToString();
        Notify(FString::Printf(TEXT("Low stock    /    %s   %.0f"),*Name,E.Value));
    }
    else RefreshFromEvent();
}

void UFarmTerminal::Notify(const FString& Text)
{
    Message=Text;
    GetWorld()->GetTimerManager().SetTimer(Dismiss,this,&UFarmTerminal::ClearMessage,5.f);
    RefreshFromEvent();
}
void UFarmTerminal::SyncSeason()
{
    auto* S=GetWorld()->GetGameState<AFarmSeason>();
    auto* M=GetWorld()->GetAuthGameMode<AFarmGameMode>();
    if (S && !S->Result.IsNone()) Show("Summary");
    else if (M && !M->GetRate()) Show("Pause");
    else if (Page=="Pause") Show(NAME_None);
    else if (Page=="Dwelling")
    {
        const auto* Console=Cast<AGreylineConsole>(Target.Get());
        if (Console && bDisplayedRest!=(Console->MinutesLeft()>0)) RefreshFromEvent();
    }
    else if (!Modal())
    {
        // Movement and basin readouts are live Slate attributes. In free
        // exploration only an active hazard has a visible minute countdown.
        const auto* PC=GetOwningPlayer<AFarmPlayerController>();
        if (Page.IsNone() && PC && PC->Exploring())
        {
            const auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
            if (!Hazards || Hazards->GetActiveType().IsNone()) return;
        }
        if (!FSlateApplication::Get().GetPressedMouseButtons().Num()) Refresh();
    }
}

void UFarmTerminal::ClearMessage() { Message.Reset(); RefreshFromEvent(); }
void UFarmTerminal::RepairFacility(AActor* Facility)
{
    auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
    if (!Hazards || !IsValid(Facility)) { Notify(TEXT("Repair target unavailable")); return; }
    if (Hazards->Repair(Facility)) ItemFoley::Use(this,"Materials");
    Notify(Hazards->GetLastMessage());
}

void UFarmTerminal::SelectionChanged()
{
    if (auto* Bed=Cast<APlantBed>(Target.Get())) Bed->OnDisplayChanged.RemoveAll(this);
    if (Target.IsValid()) Target->OnDestroyed.RemoveDynamic(this,&UFarmTerminal::Lost);
    Target=GetOwningPlayer<AFarmPlayerController>()->GetSelectedFarmActor();
    if (auto* Bed=Cast<APlantBed>(Target.Get()))
        Bed->OnDisplayChanged.AddWeakLambda(this,[this]()
        {
            if (Page=="Inspect" || Page=="Crew") RefreshFromEvent();
        });
    if (Target.IsValid()) Target->OnDestroyed.AddUniqueDynamic(this,&UFarmTerminal::Lost);
    if (!Target.IsValid()) Show(NAME_None);
    else if (auto* Console=Cast<AGreylineConsole>(Target.Get()))
    {
        Message.Reset();
        if (!Console->CanUse(GetOwningPlayer()))
        {
            Show(NAME_None);
            Notify(TEXT("Move closer to the console"));
        }
        else Show(Console->bResidence?"Dwelling":"Annex");
    }
    else if (auto* Lab=Cast<ASeedLab>(Target.Get()))
    {
        Message.Reset();
        if (Lab->CanUse(GetOwningPlayer())) Show("SeedLab");
        else { Show(NAME_None); Notify(TEXT("Move closer to the sample station")); }
    }
    else if (Target->IsA<ATradeStation>()) Command("SeedRadio");
    else if (Target->IsA<APlantBed>() || Target->IsA<AHandPump>() || Target->IsA<AFarmBuilding>()) Show("Inspect");
    else Show("Stock");
}

void UFarmTerminal::Lost(AActor*)
{
    Target.Reset();
    Show(NAME_None);
}

void UFarmTerminal::ObservedLost(AActor* Actor)
{
    if (Page!="Observe" || (Observed.IsValid() && Observed.Get()!=Actor)) return;
    Observed.Reset();
    if (Surface && GetWorld() && !GetWorld()->bIsTearingDown && IsValid(GetOwningPlayer()))
        Show("Wildlife");
}

void UFarmTerminal::DetachObserved(bool bRestorePlayer)
{
    if (auto* Animal=Observed.Get())
    {
        Animal->OnDestroyed.RemoveDynamic(this,&UFarmTerminal::ObservedLost);
        Animal->SetClanView(false);
    }
    Observed.Reset();
    FieldNote.Reset();
    auto* Viewer=GetOwningPlayer();
    if (bRestorePlayer && GetWorld() && !GetWorld()->bIsTearingDown && IsValid(Viewer) && IsValid(Viewer->GetPawn()))
        Viewer->SetViewTarget(Viewer->GetPawn());
}

void UFarmTerminal::ObserveAnimal(ABasinAnimal* Animal,bool bClan)
{
    auto* Viewer=GetOwningPlayer();
    if (!Viewer || !IsValid(Animal) || Animal->IsActorBeingDestroyed() || (bClan && !Animal->IsLeader())) return;
    GetWorld()->GetTimerManager().ClearTimer(Watch);
    if (Observed.Get()!=Animal)
    {
        DetachObserved(false);
        Observed=Animal;
        Animal->OnDestroyed.AddUniqueDynamic(this,&UFarmTerminal::ObservedLost);
    }
    WildlifeTab=Greyline::FieldTab(*Animal);
    SelectedClans.Add(WildlifeTab,Animal->GetClanId());
    FieldNote.Reset();
    // Changing from a leader portrait to its clan can reuse the same view target.
    Animal->SetClanView(bClan);
    Viewer->SetViewTarget(Animal);
    Show("Observe");
}

void UFarmTerminal::Show(FName Next)
{
    const bool WasModal=Modal();
    if (Page=="Dwelling" && Next!=Page)
        if (auto* Console=Cast<AGreylineConsole>(Target.Get())) Console->EndRest();
    if (Page=="Observe" && Next!="Observe") DetachObserved(true);
    if (Next!=Page && !Next.IsNone() && Next!="Inspect") Message.Reset();
    Page=Next;
    auto* PC=GetOwningPlayer<AFarmPlayerController>();
    if (Modal())
    {
        PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
        SetKeyboardFocus();
    }
    else if (WasModal) PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    PC->SyncFirstPersonInput();
    Refresh();
}
FReply UFarmTerminal::NativeOnPreviewMouseButtonDown(const FGeometry& G,const FPointerEvent& E)
{
    // Modal panels use UI-only input, so the controller cannot see RMB here.
    if (Modal() && E.GetEffectingButton()==EKeys::RightMouseButton)
    {
        Command("Close");
        return FReply::Handled();
    }
    return Super::NativeOnPreviewMouseButtonDown(G,E);
}

FReply UFarmTerminal::NativeOnPreviewKeyDown(const FGeometry& G,const FKeyEvent& E)
{
    if (E.GetKey()==EKeys::Escape || (Page=="Stock" && E.GetKey()==EKeys::B))
    {
        if (!E.IsRepeat()) Command("Close");
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(G,E);
}

static FString ClinicLine(Farmstead::EClinicReply Reply)
{
    using Farmstead::EClinicReply;
    switch (Reply)
    {
    case EClinicReply::Welcome: return TEXT("欢迎回来！我是乔伊。今天哪里不舒服？");
    case EClinicReply::Healthy: return TEXT("检查完啦，你现在很健康！");
    case EClinicReply::Treated: return TEXT("伤口已经处理好了，生命值已恢复。");
    case EClinicReply::Busy: return TEXT("现在不方便治疗，请稍后再试。");
    case EClinicReply::Talk: return TEXT("我夜班时喜欢听通信楼的广播。你呢？");
    case EClinicReply::Radio: return TEXT("下次听到好歌，记得告诉我歌名呀。");
    case EClinicReply::Quiet: return TEXT("那去楼上休息吧，窗边的床位很安静。");
    default: return {};
    }
}

bool UFarmTerminal::VisitEast()
{
    auto* PC=GetOwningPlayer<AFarmPlayerController>();
    if(!PC) return false;
    auto* City=GetWorld()->GetSubsystem<UCityStoreys>();
    FString Name;
    TArray<FString> Floors;
    int32 Current;
    const auto Station = Farmstead::FindStation(PC->GetPawn());
    if(City && City->Panel(PC->GetPawn(),Name,Floors,Current)) Show("CityLift");
    else if (Station.Kind == Farmstead::EStation::EastLift) Show("EastLift");
    else if (Station.Kind == Farmstead::EStation::Clinic)
    {
        NurseLine=ClinicLine(Farmstead::EClinicReply::Welcome);
        Show("Clinic");
    }
    else return false;
    return true;
}

void UFarmTerminal::Command(FName A)
{
    auto* PC=GetOwningPlayer<AFarmPlayerController>();
    if (!PC) return;
    auto* Bed=Cast<APlantBed>(Target.Get());
    auto* Pump=Cast<AHandPump>(Target.Get());
#if WITH_EDITOR
    if (A=="TestInventoryClick" || A.ToString().StartsWith(TEXT("TestClick_")))
    {
        const FName ButtonTag=A=="TestInventoryClick"?FName("GreylineInventory"):FName(*A.ToString().Mid(10));
        TFunction<TSharedPtr<SWidget>(TSharedPtr<SWidget>)> FindKey;
        FindKey=[&](TSharedPtr<SWidget> Node)->TSharedPtr<SWidget>
        {
            if (!Node || !Node->GetVisibility().IsVisible()) return nullptr;
            if (Node->GetTag()==ButtonTag) return Node;
            FChildren* Children=Node->GetChildren();
            for (int32 i=0;Children && i<Children->Num();++i)
                if (auto Found=FindKey(Children->GetChildAt(i))) return Found;
            return nullptr;
        };
        TSharedPtr<SWidget> Key=PC->IsKitOpen()?FindKey(PC->GetPackWidgetForTest()):FindKey(Surface);
        if (Key && Key->GetType()=="SButton") StaticCastSharedPtr<SButton>(Key)->SimulateClick();
        return;
    }
    if (A=="Capture")
    {
        auto View=GetWorld()->GetGameViewport()->GetGameViewportWidget();
        TArray<FColor> Pixels;
        FIntVector Size=FIntVector::ZeroValue;
        if (View && FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(),Pixels,Size)
            && Pixels.Num()==Size.X*Size.Y)
        {
            for (FColor& Pixel:Pixels) Pixel.A=255;
            FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir()/TEXT("Greyline.png")),FImageView(Pixels.GetData(),Size.X,Size.Y));
        }
        return;
    }
#endif
    if (auto* Rules=GetWorld()->GetAuthGameMode<AFarmGameMode>())
    {
        if (A=="Restart") { Rules->RestartSeason(); return; }
        if (Page=="Summary") return;
        if (A.ToString().StartsWith(TEXT("Rate")))
        {
            Rules->Speed(FCString::Atoi(*A.ToString().Mid(4)));
            return;
        }
        if (Page=="Pause") { Rules->Speed(1); return; }
    }
    if (Page=="CityLift" && A!="Close")
    {
        auto* City=GetWorld()->GetSubsystem<UCityStoreys>();
        FString Name;
        TArray<FString> Floors;
        int32 Current;
        if (!City || !City->Panel(PC->GetPawn(),Name,Floors,Current)) { Show(NAME_None); return; }
        for (int32 I=0;I<Floors.Num();++I)
            if (A==FName(*FString::Printf(TEXT("Storey%d"),I)))
            {
                if (City->Ride(Cast<ACharacter>(PC->GetPawn()),I)) Show(NAME_None);
                else Notify(TEXT("出口受阻，请选择其他楼层。"));
                return;
            }
        return;
    }
    if ((Page=="EastLift" || Page=="Clinic") && A!="Close")
    {
        if(Page=="Clinic")
        {
            const auto Reply = Farmstead::ClinicAction(PC->GetPawn(), A);
            if (Reply == Farmstead::EClinicReply::Invalid) { Show(NAME_None); return; }
            NurseLine = ClinicLine(Reply);
            Refresh();
            return;
        }
        const auto Station = Farmstead::FindStation(PC->GetPawn());
        if (Station.Kind != Farmstead::EStation::EastLift) { Show(NAME_None); return; }
        for(int I=0;I<Station.Building->Floors;++I)
            if(A==FName(*FString::Printf(TEXT("Deck%d"),I)))
            {
                if (Farmstead::Travel(PC->GetPawn(), Station, I))
                    Show(NAME_None);
                return;
            }
        return;
    }
    if (Page=="SeedLab" && A!="Close")
    {
        if (auto* Lab=Cast<ASeedLab>(Target.Get())) Notify(Lab->Act(PC,A));
        return;
    }
    if (Page=="Annex" || Page=="Dwelling")
    {
        auto* Console=Cast<AGreylineConsole>(Target.Get());
        if (!Console || !Console->CanUse(PC)) { Show(NAME_None); return; }
        if (Console->bResidence)
        {
            if (A=="Lamp") { Console->ToggleLights(); Refresh(); return; }
            if (A=="Rest")
            {
                if (Console->MinutesLeft()) Console->EndRest();
                else if (!Console->BeginRest()) { Notify(TEXT("Cannot rest during a hazard or near season end")); return; }
                Refresh();
                return;
            }
        }
        else if (auto* Stock=GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>())
        {
            if (A=="FitBay")
            {
                if (Stock->GetInstalledBays()>=Stock->MaxBays) Notify(TEXT("All racks online"));
                else if (Stock->FitBay())
                {
                    ItemFoley::Use(this,"Materials");
                    Notify(TEXT("Rack linked to storage"));
                }
                else Notify(TEXT("Need more materials or storage at maximum"));
                return;
            }
            if (A=="ReceiveAll")
            {
                const auto Beds=AGreylineConsole::AvailableBeds(GetWorld());
                int32 Count=0;
                for (auto* Ready:Beds)
                {
                    if (IsValid(Ready) && ItemFoley::Harvest(Ready,Count==0)) ++Count;
                    if (Page!="Annex") return; // The last harvest can settle the season.
                }
                Notify(FString::Printf(TEXT("Stored %d beds    /    Skipped %d beds"),Count,Beds.Num()-Count));
                return;
            }
        }
    }
    if (A=="Wildlife") { Show("Wildlife"); return; }
    if (Page=="Wildlife" || Page=="Observe")
    {
        if (A=="FieldLand" || A=="FieldAir" || A=="FieldBeasts")
        {
            WildlifeTab=A;
            Show("Wildlife");
            return;
        }
        if (Page=="Observe" && A=="NextAnimal")
        {
            const auto Herd=ABasinAnimal::Census(GetWorld());
            const int32 Current=Herd.IndexOfByKey(Observed.Get());
            if (Current==INDEX_NONE) Show("Wildlife");
            else ObserveAnimal(Herd[(Current+1)%Herd.Num()],false);
            return;
        }
        // Tags survive a change of population or a reordering of the census.
        const FString Action=A.ToString();
        const bool bMembers=Action.StartsWith(TEXT("Members_"));
        const bool bClan=Action.StartsWith(TEXT("Clan_"));
        if (Page=="Wildlife" && (bMembers || bClan || Action.StartsWith(TEXT("Observe_"))))
        {
            const FString Suffix=Action.Mid(bClan?5:8);
            if (!Suffix.IsNumeric()) return;
            const int32 Tag=FCString::Atoi(*Suffix);
            const auto Herd=ABasinAnimal::Census(GetWorld());
            const auto* Found=Herd.FindByPredicate([Tag](const ABasinAnimal* Animal)
            {
                return Animal->GetTagNumber()==Tag;
            });
            if (!Found) { Refresh(); return; }
            auto* Animal=*Found;
            if (Greyline::FieldTab(*Animal)!=WildlifeTab) return;
            if (bMembers || bClan)
            {
                if (!Animal->IsLeader()) return;
            }
            else if (Animal->GetClanId()!=SelectedClans.FindRef(WildlifeTab)) return;
            if (bMembers)
            {
                SelectedClans.Add(WildlifeTab,Animal->GetClanId());
                Refresh();
            }
            else ObserveAnimal(Animal,bClan);
            return;
        }
        if ((A=="ToClan" || A=="ToLeader" || A=="FollowYoung") && Observed.IsValid())
        {
            for (auto* Member:ABasinAnimal::Census(GetWorld()))
                if (Member->GetClanId()==Observed->GetClanId() && (A=="FollowYoung"?Member->IsYoung():Member->IsLeader()))
                {
                    ObserveAnimal(Member,A=="ToClan");
                    break;
                }
            return;
        }
        if (A=="ReverseView" && Observed.IsValid())
        {
            Observed->ReverseView();
            return;
        }
        if (A=="LogSighting" && Observed.IsValid() && !Observed->IsClanView())
        {
            FieldNote=Observed->Record()?TEXT("Recorded"):TEXT("Behavior already recorded");
            Refresh();
            return;
        }
    }
    if (A=="Pack")
    {
        Show(NAME_None);
        PC->OpenInventory();
        return;
    }
    if (A=="SeedRadio")
    {
        Filter="Seed";
        Show("Stock");
        return;
    }
    if (Page=="Stock" && (A=="RequestCarrot" || A=="RequestCabbage"))
    {
        const FName Seed=A=="RequestCarrot"?FName("Seed_Carrot"):FName("Seed_Cabbage");
        Notify(ATradeStation::RequestStarterSeed(GetWorld(), Seed) ? TEXT("One replacement seed stored") : TEXT("Check seed stock and storage space"));
        Refresh();
        return;
    }
    if (Page=="Inspect" && Bed && (A=="UseHeld" || A=="PackHeld"))
    {
        auto* Kit=PC->GetExpeditionLoadout();
        // Stale button clicks must never draw a weapon once the hand is empty.
        if (!Kit || !Kit->GetHeldCount()) return;
        const bool Pack=A=="PackHeld";
        const bool Water=Kit->GetHeldItem()=="Water";
        if (Kit->PressSlot(Pack?1:0))
            Notify(Pack?(Kit->GetHeldCount()?TEXT("Pack full. The rest is in hand."):TEXT("Stored in pack")):
                Water?TEXT("Drank one bottle"):TEXT("Ate one serving"));
        else Notify(Pack?TEXT("Pack full"):TEXT("Cannot use this item now"));
        return;
    }
    if (A=="Repair" && Page=="Inspect") { RepairFacility(Target.Get()); return; }
    if (auto* D=GetWorld()->GetSubsystem<UFarmDispatch>())
    {
        if (A=="Crew") { ClearMessage(); Show("Crew"); return; }
        const auto Op=A.ToString();
        if (Op.StartsWith(TEXT("Job")))
        {
            if (!D->Submit(FName(*Op.Mid(3)),Bed,FVector::ZeroVector)) Notify(TEXT("Station busy or requirements unmet"));
            else ClearMessage();
            return;
        }
        if (Op.StartsWith(TEXT("Locate")))
        {
            const int32 Id=FCString::Atoi(*Op.Mid(6));
            for (auto Weak:D->Crew)
                if (Weak.IsValid() && Weak->Number==Id)
                {
                    Show(NAME_None);
                    PC->SetViewTargetWithBlend(Weak.Get(),.25f);
                    GetWorld()->GetTimerManager().SetTimer(Watch,FTimerDelegate::CreateWeakLambda(PC,[PC]()
                    {
                        if (PC->GetPawn()) PC->SetViewTargetWithBlend(PC->GetPawn(),.25f);
                    }),3.f,false);
                    break;
                }
            return;
        }
        if (Op.StartsWith(TEXT("Cancel"))) { D->Cancel(FCString::Atoi(*Op.Mid(6))); return; }
        if (A=="Contract") { Show(NAME_None); PC->BeginPlacement(true); Notify(TEXT("Choose a site and confirm dispatch")); return; }
    }
    if (Page=="Stock" && A.ToString().StartsWith(TEXT("Pack_")))
    {
        const FName Id(*A.ToString().Mid(5));
        auto* Stock=GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
        auto* Kit=PC->GetExpeditionLoadout();
        if (Kit && Kit->PackProvision(Stock,Id))
            Notify(FString::Printf(TEXT("%s   /   %d in pack"),*Stock->ResourceLabel(Id),Kit->GetCarryQuantity(Id)));
        else Notify(TEXT("No stock or pack full"));
        Refresh();
        return;
    }
    if (A=="Close")
    {
        if (Page=="Help") PC->AcknowledgeControls();
        Show(NAME_None);
        ClearMessage();
    }
    else if (A=="Stock" || A=="Build" || A=="Defense" || A=="Help") Show(A);
    else if (A=="All" || A=="Seed" || A=="Harvest" || A=="Water" || A=="Combat" || A=="Food")
    {
        Filter=A=="All"?NAME_None:A;
        Refresh();
    }
    else if (A=="WatchMG" || A=="WatchBeam")
    {
        Show(NAME_None);
        PC->BeginSentry(A=="WatchBeam");
    }
    else if (A=="RepairGate" || A=="RepairNorthGate")
    {
        auto* Guard=ANightWatch::Find(GetWorld());
        const bool North=A=="RepairNorthGate";
        auto* Gate=Guard?Guard->GetFarmGate(North):nullptr;
        const bool Full=Gate?Gate->GetIntegrity()>=100.f:Guard && Guard->GetGateHealth()>=100.f;
        const bool Repaired=Gate?Gate->Restore():(!North && Guard && Guard->Restore());
        const TCHAR* Name=Gate?(North?TEXT("North gate"):TEXT("South gate")):TEXT("Gate");
        Notify(FString::Printf(TEXT("%s  /  %s"),Name,Repaired ? TEXT("Restored") :
            Full ? TEXT("Already at full integrity") : TEXT("Repair requires 2 materials")));
        Refresh();
    }
    else if (A=="Place")
    {
        Show(NAME_None);
        PC->BeginPlacement();
        Notify(TEXT("Place shelter on open ground    /    RMB to cancel"));
    }
    else if (A=="Upgrade") Notify(PC->UpgradeSelectedBed()?TEXT("Greenhouse installed"):TEXT("Select a basic bed and bring 3 materials"));
    else if (A=="Press" && Pump)
    {
        const float Added=ItemFoley::Pump(Pump);
        Notify(Added>0?FString::Printf(TEXT("Water reserve    +%.0f"),Added):FString(Pump->GetDurability()<=0?TEXT("Well broken"):TEXT("Well full")));
    }
    else if (A=="Collect" && Bed) Notify(Bed->HarvestToHand()?TEXT("Harvest in hand    /    1 Eat    2 Pack"):TEXT("Check ripeness and free your hand"));
    else if ((A=="Carrot" || A=="Cabbage" || ASeedLab::Unlocked(GetWorld(),A)) && Bed) Notify(ItemFoley::Sow(Bed,A)?TEXT("Seeds planted"):TEXT("Check seed stock and bed"));
    else if (A=="Irrigate" && Bed)
    {
        const bool Due=Bed->NeedsWater();
        Notify(ItemFoley::Irrigate(Bed)?TEXT("Watered this bed    /    1 bottle used"):
            Due?TEXT("Pack a bottle of water first"):TEXT("No water needed yet"));
    }
}

namespace Greyline
{
    const FLinearColor Ink=FColor::FromHex("111C1CF9");
    const FLinearColor Umber=FColor::FromHex("2C403EFF");
    const FLinearColor Recess=FColor::FromHex("1D2C2CFF");
    const FLinearColor Scrim=FColor::FromHex("071211AD");
    const FLinearColor Cream=FColor::FromHex("F4EAD3FF");
    const FLinearColor Amber=FColor::FromHex("EBA951FF");
    const FLinearColor Mist=FColor::FromHex("AFC3BAFF");
    const FLinearColor Leaf=FColor::FromHex("BCD592FF");
    const FLinearColor Blue=FColor::FromHex("83C4BFFF");
    const FLinearColor Rule=FColor::FromHex("465C54");
    const FLinearColor Quiet=FColor::FromHex("81978E");
    const FButtonStyle& KeyStyle()
    {
        static const FButtonStyle Style=FButtonStyle()
            .SetNormal(FSlateColorBrush(FLinearColor::White))
            .SetHovered(FSlateColorBrush(FLinearColor(1.66f,1.72f,1.60f)))
            .SetPressed(FSlateColorBrush(FLinearColor(0.77f,0.77f,0.77f)))
            .SetNormalPadding(FMargin(0,1)).SetPressedPadding(FMargin(0,2,0,0));
        return Style;
    }
    const FProgressBarStyle& Gauge()
    {
        static const FProgressBarStyle Style=FProgressBarStyle()
            .SetBackgroundImage(FSlateColorBrush(Umber))
            .SetFillImage(FSlateColorBrush(FLinearColor::White));
        return Style;
    }
    TSharedRef<STextBlock> Label(const FString& S,int Size=15,FLinearColor C=Cream)
    {
        return SNew(STextBlock).Text(FText::FromString(S)).ColorAndOpacity(C)
            .Font(FCoreStyle::GetDefaultFontStyle(Size>=16?"Bold":"Regular",Size));
    }
    TSharedRef<SBorder> Plate(TSharedRef<SWidget> W,FLinearColor C=Ink,float Pad=14)
    {
        return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(C).Padding(Pad)[W];
    }
    TSharedRef<SHorizontalBox> Pair(TSharedRef<SWidget> Left,TSharedRef<SWidget> Right)
    {
        return SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Left]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Right];
    }

    TSharedRef<SBox> Divider(FLinearColor Tint=Rule, float H=1.f)
    {
        return SNew(SBox).HeightOverride(H)[Plate(SNullWidget::NullWidget,Tint,0)];
    }
    TSharedRef<STextBlock> Stamp(const FString& Name,FLinearColor Tint=Blue,int32 Point=11)
    {
        FSlateFontInfo Type=FCoreStyle::GetDefaultFontStyle("Bold",Point);
        Type.LetterSpacing=115;
        return SNew(STextBlock).Text(FText::FromString(Name.ToUpper())).Font(Type).ColorAndOpacity(Tint);
    }
    TSharedRef<SWidget> GaugeTrack(float Value, float Max,FLinearColor Color)
    {
        return SNew(SBox).HeightOverride(6)[SNew(SProgressBar).Style(&Gauge())
            .Percent(Max>0?FMath::Clamp(Value/Max,0.f,1.f):0.f).FillColorAndOpacity(Color)];
    }
    FName Forecast(const UFarmDisasterSubsystem& Hazards, const AFarmSeason& Season, int32 Deadline, int32& Day)
    {
        if (!Hazards.GetActiveType().IsNone()) return Hazards.GetActiveType();
        for (Day=Season.Day+(Season.Minute>=Hazards.GetStartMinute());Day<=Deadline;++Day)
        {
            const FName Type=Hazards.GetScheduledType(Day);
            if (!Type.IsNone()) return Type;
        }
        return NAME_None;
    }

    FString Protection(UFarmDisasterSubsystem& Hazards,AActor* Facility,FName Type)
    {
        if (Type.IsNone()) return TEXT("No alerts");
        const float Factor=Hazards.GetDamageMultiplier(Facility,Type);
        if (Factor<=0) return TEXT("Immune");
        if (Factor>=1) return TEXT("Exposed");
        return FString::Printf(TEXT("Damage -%.0f%%"),(1.f-Factor)*100);
    }
}

void UFarmTerminal::Refresh()
{
    using namespace Greyline;
    auto* PC=GetOwningPlayer<AFarmPlayerController>();
    auto* Dispatch=GetWorld()->GetSubsystem<UFarmDispatch>();
    auto* Bed=Cast<APlantBed>(Target.Get());
    auto* Stock=GetGameInstance()?GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>():nullptr;
    if (!PC || !Stock || !Surface) return;
    GetWorld()->GetTimerManager().ClearTimer(DeferredRefresh);
    GetWorld()->GetTimerManager().ClearTimer(WarningTimer);
    Surface->ClearChildren();
    auto ActionKey=[this](TSharedRef<SWidget> Content,FName Action,FLinearColor Ground,FMargin Inset)
    {
        return SNew(SButton).Tag(Action=="Stock"?FName("GreylineInventory"):Action)
            .ButtonStyle(&KeyStyle()).IsFocusable(false).ContentPadding(Inset)
            .ButtonColorAndOpacity(Ground).HAlign(HAlign_Center).VAlign(VAlign_Center)
            .OnClicked_Lambda([Weak=TWeakObjectPtr<UFarmTerminal>(this),Action]()
            {
                if (Weak.IsValid()) Weak->Command(Action);
                return FReply::Handled();
            })[Content];
    };
    auto Button=[&](const FString& Title,FName Action,bool Highlight=false)
    {
        const bool Caution=Action=="Restart";
        return ActionKey(Label(Title,14,Highlight?Ink:Caution?FLinearColor(FColor::FromHex("FFAC89")):Cream),
                   Action,Highlight?Amber:Umber,FMargin(13,8));
    };
    auto Put=[this](EHorizontalAlignment X,EVerticalAlignment Y,FMargin M,TSharedRef<SWidget> Widget)
    {
        Surface->AddSlot().HAlign(X).VAlign(Y).Padding(M)[Widget];
    };
    auto Row=[](TSharedRef<SHorizontalBox> R,TSharedRef<SWidget> Item)
    {
        R->AddSlot().AutoWidth().Padding(2,0).VAlign(VAlign_Center)[Item];
    };
    // The journal and the viewfinder read the same live animal. Time continues
    // to pass, without rebuilding the camera controls on every gameplay tick.
    auto Live=[](ABasinAnimal* Animal)
    {
        auto Text=Label(TEXT(""),14,Leaf);
        Text->SetAutoWrapText(true);
        Text->SetText(TAttribute<FText>::CreateLambda([Weak=TWeakObjectPtr<ABasinAnimal>(Animal)]()
        {
            return FText::FromString(Weak.IsValid()?Weak->StatusText():FString(TEXT("Target gone")));
        }));
        return Text;
    };
    if (Page=="Observe")
    {
        auto* Animal=Observed.Get();
        if (!Animal)
        {
            Put(HAlign_Center,VAlign_Bottom,FMargin(32),Button(TEXT("Field guide"),"Wildlife",true));
            return;
        }
        const bool bClan=Animal->IsClanView();
        auto Card=SNew(SVerticalBox);
        const FString Heading=FString::Printf(TEXT("Group %02d    /    %s"),Animal->GetClanId(),
            bClan?*Animal->ClanTitle():*Animal->NamePlate());
        Card->AddSlot().AutoHeight()[Label(Heading,19,Amber)];
        auto Status=SNew(SHorizontalBox);
        if (bClan) Row(Status,Label(TEXT("Leader    "),15,Mist));
        Row(Status,Live(Animal));
        Card->AddSlot().AutoHeight().Padding(0,6,0,0)[Status];
        Put(HAlign_Left,VAlign_Top,FMargin(32),Plate(Card,Ink,15));
        Put(HAlign_Right,VAlign_Top,FMargin(32),Button(TEXT("Exit    Esc"),"Close"));
        auto Actions=SNew(SHorizontalBox);
        if (!bClan)
        {
            Row(Actions,Button(TEXT("Record"),"LogSighting",true));
            Row(Actions,Button(TEXT("Group"),"ToClan"));
        }
        if (bClan || Animal->IsYoung()) Row(Actions,Button(TEXT("Leader"),"ToLeader"));
        if (!Animal->IsYoung()) Row(Actions,Button(TEXT("Young"),"FollowYoung",bClan));
        Row(Actions,Button(TEXT("Side"),"ReverseView"));
        Row(Actions,Button(TEXT("Next"),"NextAnimal"));
        Row(Actions,Button(TEXT("Guide"),"Wildlife"));
        auto Note=Label(TEXT("Select an individual to record behavior"),14,Mist);
        Note->SetAutoWrapText(true);
        if (!bClan)
            Note->SetText(TAttribute<FText>::CreateLambda([Weak=Observed]()
            {
                return FText::FromString(Weak.IsValid()?Weak->Notes():FString());
            }));
        auto Bar=SNew(SVerticalBox);
        Bar->AddSlot().AutoHeight().Padding(2,0,0,6)[Label(Animal->Account(),15)];
        Bar->AddSlot().AutoHeight()[Pair(Note,Actions)];
        Put(HAlign_Center,VAlign_Bottom,FMargin(0,0,0,24),
            SNew(SBox).WidthOverride(1100)[Plate(Bar,Ink,14)]);
        if (!FieldNote.IsEmpty())
            Put(HAlign_Right,VAlign_Top,FMargin(0,96,32,0),Plate(Label(FieldNote,14,Ink),Amber,8));
        return;
    }
    auto* Rules=GetWorld()->GetAuthGameMode<AFarmGameMode>();
    auto* Season=GetWorld()->GetGameState<AFarmSeason>();
    auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
    const bool bTravelHUD=Page.IsNone() && PC->Exploring();
    const bool Active=Hazards && !Hazards->GetActiveType().IsNone();
    int32 ForecastDay=0;
    const FName Risk=(!bTravelHUD || Active) && Hazards && Season && Rules
        ? Forecast(*Hazards,*Season,Rules->Deadline,ForecastDay) : NAME_None;
    FString Advisory=TEXT("No hazards forecast this season");
    if (Active)
        Advisory=FString::Printf(TEXT("%s active    /    %d min left"),HazardTitle(Risk),Hazards->GetMinutesLeft());
    else if (!Risk.IsNone())
        Advisory=FString::Printf(TEXT("Day %d   %02d:%02d    /    %s"),ForecastDay,
            Hazards->GetStartMinute()/60,Hazards->GetStartMinute()%60,HazardTitle(Risk));
    const auto Total=bTravelHUD ? FString() : FString::Printf(TEXT("Storage  %d / %d     Materials  %d"),
        Stock->GetUsedCapacity(),Stock->GetCapacity(),Stock->GetQuantity("Materials"));
    const FString ShiftTime=Season?FString::Printf(TEXT("Day %02d     %02d:%02d"),Season->Day,Season->Minute/60,Season->Minute%60):FString();
    if (!PC->Exploring() && !Modal() && Rules && Season)
    {
        auto Shift=SNew(SVerticalBox);
        Shift->AddSlot().AutoHeight()[Stamp(TEXT("Greyline   04"),Amber)];
        Shift->AddSlot().AutoHeight()[Label(ShiftTime,17)];
        auto Station=SNew(SHorizontalBox);
        Row(Station,Greyline::Mark("Greyline",41,Amber));
        Row(Station,SNew(SBox).Padding(FMargin(10,0,16,0))[Shift]);
        Row(Station,Label(Season->Weather,14,Blue));
        auto Journal=SNew(SVerticalBox);
        Journal->AddSlot().AutoHeight()[Station];
        Journal->AddSlot().AutoHeight().Padding(0,10)[Divider()];
        Journal->AddSlot().AutoHeight()[Pair(Stamp(TEXT("Recovery")),Label(FString::Printf(TEXT("By day %02d"),Rules->Deadline),13,Mist))];
        Journal->AddSlot().AutoHeight().Padding(0,5,0,0)[Pair(
            Label(FString::Printf(TEXT("Harvest  %d / %d"),Season->Harvested,Rules->TargetProduce),14),
            Label(FString::Printf(TEXT("Builds  %d / %d"),Season->Facilities,Rules->TargetFacilities),14))];
        if (Dispatch && !Dispatch->Queue.IsEmpty())
            Journal->AddSlot().AutoHeight().Padding(0,5,0,0)[Label(FString::Printf(TEXT("Crew jobs    %d"),Dispatch->Queue.Num()),14,Amber)];
        Put(HAlign_Left,VAlign_Top,FMargin(24),Plate(Journal,Ink,14));

        auto Rates=SNew(SHorizontalBox);
        for (int32 Rate : {0,1,2,4})
        {
            const bool Selected=Rules->GetRate()==Rate;
            Row(Rates,ActionKey(Stamp(Rate?FString::Printf(TEXT("%d×"),Rate):FString(TEXT("Pause")),Selected?Ink:Cream,12),
                FName(*FString::Printf(TEXT("Rate%d"),Rate)),Selected?Amber:Recess,FMargin(14,8)));
        }
        Put(HAlign_Center,VAlign_Top,FMargin(0,24),Plate(Rates,Ink,4));
        if (Page.IsNone())
        {
            auto Stores=SNew(SVerticalBox);
            Stores->AddSlot().AutoHeight()[Stamp(TEXT("Depot"))];
            Stores->AddSlot().AutoHeight().Padding(0,5)[Label(Total,14)];
            Stores->AddSlot().AutoHeight()[GaugeTrack(Stock->GetUsedCapacity(),Stock->GetCapacity(),Blue)];
            Put(HAlign_Right,VAlign_Top,FMargin(24),Plate(Stores,Ink,13));
        }
        auto Bar=SNew(SHorizontalBox);
        auto Tab=[&](FName Action,const TCHAR* Title,bool Highlight=false)
        {
            auto Face=SNew(SHorizontalBox);
            Row(Face,Greyline::Mark(Action,25,Highlight?Ink:Amber));
            Row(Face,Stamp(Title,Highlight?Ink:Cream,12));
            if (Action=="Pack") Row(Face,Plate(Stamp(TEXT(" B"),Mist,10),Umber,3));
            Row(Bar,ActionKey(Face,Action,Highlight?Amber:Recess,FMargin(12,10)));
        };
        Tab("Pack",TEXT("Pack")); Tab("Stock",TEXT("Stock")); Tab("Build",TEXT("Build")); Tab("Crew",TEXT("Crew"));
        Tab("Defense",TEXT("Hazards"),Active); Tab("Wildlife",TEXT("Fauna")); Tab("Help",TEXT("Guide"));
        Put(HAlign_Center,VAlign_Bottom,FMargin(0,0,0,22),Plate(Bar,Ink,5));
    }
    if (!Modal() && (Active || (!PC->Exploring() && !Risk.IsNone())))
    {
        auto Alert=SNew(SHorizontalBox);
        Row(Alert,Greyline::Mark("Advisory",19,Active?Ink:Amber));
        Row(Alert,Label(Advisory,13,Active?Ink:Cream));
        Put(HAlign_Left,VAlign_Top,FMargin(24,PC->Exploring()?24:Dispatch && !Dispatch->Queue.IsEmpty()?213:187,0,0),
            Plate(Alert,Active?Amber:Ink,9));
    }
    if (!Modal() && !Message.IsEmpty())
    {
        const bool OnFoot=PC->Exploring() && !PC->IsDriving() && !PC->IsJetpackActive();
        Put(HAlign_Left,VAlign_Bottom,FMargin(24,0,0,OnFoot?175:220),Plate(Label(Message,15,Amber)));
    }
    if (!Modal() && PC->Exploring() && PC->GetPawn())
    {
        TWeakObjectPtr<AFarmPlayerController> VisitorPC(PC);
        auto Wayfinding=Label(TEXT(""),15,Amber);
        Wayfinding->SetText(TAttribute<FText>::CreateLambda([VisitorPC]()
        {
            if (!VisitorPC.IsValid() || VisitorPC->IsDriving() || VisitorPC->IsJetpackActive()) return FText::GetEmpty();
            auto* City=VisitorPC->GetWorld()->GetSubsystem<UCityStoreys>();
            return City?FText::FromString(City->Hint(VisitorPC->GetPawn())):FText::GetEmpty();
        }));
        auto Sign=Plate(Wayfinding,Ink,9);
        Sign->SetVisibility(TAttribute<EVisibility>::CreateLambda([Wayfinding]()
        {
            return Wayfinding->GetText().IsEmpty()?EVisibility::Collapsed:EVisibility::HitTestInvisible;
        }));
        Put(HAlign_Center,VAlign_Bottom,FMargin(0,0,0,118),Sign);
        // A monster can finish its warning before the next calendar minute.
        auto Warning=Label(TEXT(""),16,Amber);
        auto Banner=Plate(Warning,Ink,12);
        Banner->SetVisibility(EVisibility::Collapsed);
        Put(HAlign_Center,VAlign_Bottom,FMargin(0,0,0,165),Banner);
        auto UpdateWarning=FTimerDelegate::CreateWeakLambda(this,[this,Warning,Banner]()
        {
            FString Alert;
            if (const auto* Visitor=GetOwningPlayerPawn())
            {
                for (TActorIterator<ABasinAnimal> It(GetWorld()); It; ++It)
                {
                    if (!It->IsMonster() || !It->IsLeader()) continue;
                    Alert=It->WarningText(Visitor->GetActorLocation());
                    if (!Alert.IsEmpty()) break;
                }
            }
            if (Alert==Warning->GetText().ToString()) return;
            Warning->SetText(FText::FromString(Alert));
            Banner->SetVisibility(Alert.IsEmpty()?EVisibility::Collapsed:EVisibility::HitTestInvisible);
        });
        UpdateWarning.Execute();
        GetWorld()->GetTimerManager().SetTimer(WarningTimer,UpdateWarning,.3f,true);
    }
    if (Page.IsNone() && PC->IsDriving())
    {
        auto Bar=SNew(SHorizontalBox);
        const auto* Vehicle=PC->GetRover();
        Row(Bar,Plate(Stamp(Vehicle->Callsign(),Ink,13),Amber,9));
        auto Speed=Label(TEXT(""),17,Cream);
        Speed->SetText(TAttribute<FText>::CreateLambda([Weak=TWeakObjectPtr<AFarmPlayerController>(PC)]()
        {
            const float Kmh=Weak.IsValid()?Weak->GetRoverSpeedKmh():0.f;
            if (Weak.IsValid() && Weak->IsDriving() && Weak->GetRover()->Aircraft())
                return FText::FromString(FString::Printf(TEXT("  %.0f km/h   %.1f m"),Kmh,Weak->GetRover()->GetHeightMeters()));
            return FText::FromString(FString::Printf(TEXT("  %s   %02d km/h"),Kmh<-.5f?TEXT("R"):Kmh>.5f?TEXT("D"):TEXT("P"),FMath::RoundToInt(FMath::Abs(Kmh))));
        }));
        Row(Bar,SNew(SBox).Padding(FMargin(0,0,12,0))[Speed]);
        Row(Bar,Label(Vehicle->Aircraft()?TEXT("   WASD Fly    Space Up    Ctrl Down    Shift Brake    LMB Fire    G View    F Exit  ")
            :Vehicle->Armed()?TEXT("   WASD Drive   Space Brake   Mouse Aim   LMB Fire   G View   F Exit  ")
            :TEXT("     WASD Drive    Space Brake    G View    F Exit at rest  "),14,Mist));
        Put(HAlign_Center,VAlign_Bottom,FMargin(0,0,0,24),Plate(Bar,Ink,8));
    }
    else if (Page.IsNone() && PC->IsJetpackActive())
    {
        auto Bar=SNew(SHorizontalBox);
        auto Gear=Label(TEXT(""),16,Ink);
        Gear->SetText(TAttribute<FText>::CreateLambda([Weak=TWeakObjectPtr<AFarmPlayerController>(PC)]()
        {
            if (!Weak.IsValid()) return FText::GetEmpty();
            return FText::FromString(FString::Printf(TEXT(" Jet  %d / 5  %s"), Weak->GetJetpackGear(),
                Weak->IsSprinting()?TEXT("Boost "):TEXT("")));
        }));
        auto Readout=Label(TEXT(""),16,Cream);
        Readout->SetText(TAttribute<FText>::CreateLambda([Weak=TWeakObjectPtr<AFarmPlayerController>(PC)]()
        {
            if (!Weak.IsValid() || !Weak->GetPawn()) return FText::GetEmpty();
            const auto Velocity=Weak->GetPawn()->GetVelocity()*UGameplayStatics::GetGlobalTimeDilation(Weak.Get());
            return FText::FromString(FString::Printf(TEXT("   Alt %.1f m    %.1f / %.1f m/s"),
                Weak->GetJetpackAltitudeMeters(),Velocity.Size2D()*.01,
                Weak->GetJetpackCruiseMps()*(Weak->IsSprinting()?1.25f:1.f)));
        }));
        Row(Bar,Plate(Gear,Blue,7));
        Row(Bar,Readout);
        Row(Bar,Label(TEXT("     1-5 / Wheel   Space Up   Ctrl Down   Shift Boost   J Off  "),14,Mist));
        Put(HAlign_Center,VAlign_Bottom,FMargin(0,0,0,24),Plate(Bar,Ink,8));
    }
    else if (Page.IsNone() && !PC->IsFirstPerson() && PC->CanEnterRover())
    {
        Put(HAlign_Center,VAlign_Bottom,FMargin(0,0,0,PC->Exploring()?28:100),
            Plate(Label(FString::Printf(TEXT("F    Board %s"),PC->GetRover()->Callsign()),16,Amber),Ink,11));
    }
    if (Page.IsNone() && !PC->IsDriving() && PC->IsJetpackActive() && PC->IsFirstPerson())
    {
        Put(HAlign_Center,VAlign_Center,FMargin(0),Plate(Plate(SNew(SBox).WidthOverride(3).HeightOverride(3),Cream,0),Ink,1));
    }
    if (Page.IsNone() && PC->Exploring())
    {
        const TWeakObjectPtr<AFarmPlayerController> Player(PC);
        auto CaptionText = Label(TEXT(""), 14, Cream);
        CaptionText->SetWrapTextAt(488.f);
        CaptionText->SetText(TAttribute<FText>::CreateLambda([Player]()
        {
            return Player.IsValid() && IsValid(Player->Basin)
                ? FText::FromString(Player->Basin->Readout()) : FText::GetEmpty();
        }));
        Put(HAlign_Left,VAlign_Top,FMargin(24,94,0,0),SNew(SBox)
            .Visibility_Lambda([Player]()
            {
                return Player.IsValid() && IsValid(Player->Basin) && !Player->Basin->Readout().IsEmpty()
                    ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
            })[Plate(CaptionText,Ink,13)]);
    }
    if (Page.IsNone()) return;
    if (Modal())
        Put(HAlign_Fill,VAlign_Fill,FMargin(0),Plate(SNullWidget::NullWidget,Scrim,0));
    auto List=SNew(SVerticalBox);
    auto Add=[List](TSharedRef<SWidget> W){List->AddSlot().AutoHeight().Padding(0,5)[W];};
    auto Meter=[&](FString Title,float N,float Max,FLinearColor C)
    {
        Add(Pair(Label(Title,14,Mist),Label(FString::Printf(TEXT("%.0f  /  %.0f"),N,Max),15)));
        Add(GaugeTrack(N,Max,C));
    };
    FString Caption;
    if (Page=="CityLift")
    {
        Caption=TEXT("电梯  /  选择楼层");
        FString Name;
        TArray<FString> Floors;
        int32 Current;
        auto* City=GetWorld()->GetSubsystem<UCityStoreys>();
        if (City && City->Panel(PC->GetPawn(),Name,Floors,Current))
        {
            Add(Pair(Label(Name,17,Cream),Label(TEXT("当前  ")+Floors[Current],16,Amber)));
            if (Floors.Num()>8)
            {
                auto Shortcuts=SNew(SHorizontalBox);
                Row(Shortcuts,Button(TEXT("返回首层"),"Storey0"));
                Row(Shortcuts,Button(TEXT("前往顶层"),FName(*FString::Printf(TEXT("Storey%d"),Floors.Num()-1))));
                Add(Shortcuts);
            }
            constexpr int32 Columns=7;
            for (int32 I=0;I<Floors.Num();I+=Columns)
            {
                auto Keys=SNew(SHorizontalBox);
                for (int32 J=I;J<I+Columns;++J)
                    Keys->AddSlot().FillWidth(1).Padding(2,0)[Floors.IsValidIndex(J)
                        ?Button(Floors[J],FName(*FString::Printf(TEXT("Storey%d"),J)),J==Current)
                        :SNullWidget::NullWidget];
                Add(Keys);
            }
            Add(Label(TEXT("到站后走出升降台。按 E 再次选层。"),14,Mist));
        }
    }
    else if (Page=="EastLift")
    {
        Caption=TEXT("升降台  /  选择楼层");
        const auto Station = Farmstead::FindStation(PC->GetPawn());
        if (Station.Kind == Farmstead::EStation::EastLift)
            for(int I=Station.Building->Floors-1;I>=0;--I)
            {
                const bool Current = I == Station.Floor;
                Add(Button(FString::Printf(TEXT("%02d F    %s"),I+1,Current?TEXT("当前楼层"):TEXT("前往")),
                    FName(*FString::Printf(TEXT("Deck%d"),I)),Current));
            }
    }
    else if (Page=="Clinic")
    {
        Caption=TEXT("医疗中心  /  乔伊");
        Add(Label(NurseLine,16,Leaf));
        if(auto* Kit=PC->GetExpeditionLoadout()) Meter(TEXT("HP"),Kit->GetHealth(),100,Leaf);
        Add(Button(TEXT("请帮我治疗   ·   免费"),"Treat",true));
        Add(Button(TEXT("聊聊夜班"),"Talk"));
        Add(Button(TEXT("我也爱听广播"),"Radio"));
        Add(Button(TEXT("我更喜欢安静"),"Quiet"));
    }
    else if (Page=="SeedLab")
    {
        auto* Lab=Cast<ASeedLab>(Target.Get());
        if (!Lab) return;
        const bool Field=Lab->SiteIndex>=0;
        Caption=Field?TEXT("Sample cache"):Lab->bHatch?TEXT("Sample intake"):TEXT("Seed analysis");
        int32 Count=0;
        for (int32 I=0;I<3;++I) Count+=Lab->Stage(I)==ERecoveryStage::Archived;
        if (!Field) Meter(TEXT("Season archive"),Count,3,Leaf);
        for (int32 I=0;I<3;++I)
        {
            if (Field && Lab->SiteIndex!=I) continue;
            const auto& Crop=ASeedLab::Crops[I];
            const auto State=Lab->Stage(I);
            const bool Done=State==ERecoveryStage::Archived;
            const FString Status=Done?FString::Printf(TEXT("%s   ·   Stock %d"),Crop.Name,Stock->GetQuantity(Crop.Seed())):
                State==ERecoveryStage::Field?TEXT("In field"):State==ERecoveryStage::Carried?TEXT("Bagged"):TEXT("Pending");
            Add(Pair(Label(Crop.Site,15),Label(Status,15,Done?Leaf:Amber)));
            const FName Key=Lab->ActionFor(I);
            if (!Key.IsNone() && (!Done || Stock->GetQuantity(Crop.Seed())==0))
                Add(Button(Field?TEXT("Collect sample"):Done?TEXT("Replace seed    +1"):State==ERecoveryStage::Carried?
                    TEXT("Register"):TEXT("Analyze    +3 seeds"),Key,true));
        }
        Add(Label(Field?TEXT("Find the red-striped lab south of the fields."):Lab->bHatch?
            TEXT("Use the analyzer on your left as you enter."):TEXT("Claim a replacement once your seeds run out."),14,Mist));
    }
    if (Page=="Annex")
    {
        Caption=TEXT("Depot expansion");
        Meter(TEXT("Total stock"),Stock->GetUsedCapacity(),Stock->GetCapacity(),Amber);
        Add(Label(FString::Printf(TEXT("Racks   %d / %d       Materials   %d"),
            Stock->GetInstalledBays(),Stock->MaxBays,Stock->GetQuantity("Materials")),15,Mist));
        if (Stock->GetInstalledBays()<Stock->MaxBays)
            Add(Button(FString::Printf(TEXT("Add row   +%d slots   /   %d materials"),
                Stock->SlotsPerBay,Stock->NextBayCost()),"FitBay",true));
        else Add(Label(TEXT("Both rows online"),15,Leaf));
        Add(Label(TEXT("Harvest in bed order. Assigned beds are skipped."),14,Mist));
        Add(Label(TEXT("If a batch won't fit, it stays on the bed."),14,Mist));
        Add(Button(TEXT("Harvest all"),"ReceiveAll"));
        Add(Button(TEXT("View stock"),"Stock"));
    }
    if (Page=="Dwelling")
    {
        Caption=TEXT("Sundial Cabin");
        if (auto* Console=Cast<AGreylineConsole>(Target.Get()))
        {
            Add(Label(Advisory,14,Active?Amber:Mist));
            auto Clock=Label(TEXT(""),16,Cream);
            Clock->SetText(TAttribute<FText>::CreateLambda([Weak=TWeakObjectPtr<AGreylineConsole>(Console)]()
            {
                const auto* S=Weak.IsValid()?Weak->GetWorld()->GetGameState<AFarmSeason>():nullptr;
                if (!S) return FText::GetEmpty();
                return FText::FromString(FString::Printf(TEXT("Day %d    %02d:%02d     %s"),S->Day,S->Minute/60,S->Minute%60,
                    Weak->MinutesLeft()?*FString::Printf(TEXT("Resting    %d min left"),Weak->MinutesLeft()):TEXT("Awake")));
            }));
            Add(Clock);
            Add(Button(Console->LightsOn()?TEXT("Lights off"):TEXT("Lights on"),"Lamp"));
            bDisplayedRest=Console->MinutesLeft()>0;
            Add(Button(bDisplayedRest?TEXT("Wake up"):TEXT("Rest 2 hours    /    4x"),"Rest",true));
            Add(Label(TEXT("Farm stays active. Hazards or closing this panel end rest."),14,Mist));
        }
    }
    if (Page=="Wildlife")
    {
        Caption=TEXT("Wildlife register");
        const auto Herd=ABasinAnimal::Census(GetWorld());
        auto Tabs=SNew(SHorizontalBox);
        Row(Tabs,Button(TEXT("Ground"),"FieldLand",WildlifeTab=="FieldLand"));
        Row(Tabs,Button(TEXT("Air"),"FieldAir",WildlifeTab=="FieldAir"));
        Row(Tabs,Button(TEXT("Mutants"),"FieldBeasts",WildlifeTab=="FieldBeasts"));
        TArray<ABasinAnimal*> Leaders;
        for (auto* Animal:Herd)
            if (Animal->IsLeader() && FieldTab(*Animal)==WildlifeTab) Leaders.Add(Animal);
        Add(Pair(Tabs,Label(FString::Printf(TEXT("Active %d / %d    ·    Groups %d"),
            Herd.Num(),ABasinAnimal::PopulationLimit(),Leaders.Num()),15,Mist)));
        if (Leaders.IsEmpty())
        {
            SelectedClans.Remove(WildlifeTab);
            Add(Plate(Label(TEXT("No active groups here. Switch categories or visit a habitat listed below."),15,Cream),Umber,12));
        }
        else
        {
            const int32 Previous=SelectedClans.FindRef(WildlifeTab);
            const auto* Match=Leaders.FindByPredicate([Previous](const ABasinAnimal* Animal){ return Animal->GetClanId()==Previous; });
            auto* Selection=Match?*Match:Leaders[0];
            SelectedClans.Add(WildlifeTab,Selection->GetClanId());
            auto Clans=SNew(SVerticalBox);
            auto Members=SNew(SVerticalBox);
            Clans->AddSlot().AutoHeight().Padding(0,6)[Label(TEXT("Groups and leaders"),15,Mist)];
            Members->AddSlot().AutoHeight().Padding(0,6)[Label(FString::Printf(TEXT("Group %02d    ·    %s    /    Members"),
                Selection->GetClanId(),*Selection->GetHabitatName()),15,Amber)];
            for (auto* Leader:Leaders)
            {
                const bool Selected=Leader==Selection;
                auto Info=SNew(SVerticalBox);
                // Keep both age counts visible beside the controls for four-digit city tags.
                auto Title=Label(FString::Printf(TEXT("%02d  %s"),Leader->GetClanId(),*Leader->ClanTitle()),15,Selected?Amber:Cream);
                Title->SetAutoWrapText(true);
                Info->AddSlot().AutoHeight()[Title];
                Info->AddSlot().AutoHeight().Padding(0,3,0,0)[Live(Leader)];
                auto Controls=SNew(SHorizontalBox);
                Row(Controls,Button(TEXT("Members"),FName(*FString::Printf(TEXT("Members_%d"),Leader->GetTagNumber())),Selected));
                Row(Controls,Button(TEXT("Group"),FName(*FString::Printf(TEXT("Clan_%d"),Leader->GetTagNumber()))));
                Clans->AddSlot().AutoHeight().Padding(0,2)[Plate(Pair(Info,Controls),Selected?Umber:Recess,8)];
            }
            for (auto* Member:Herd)
            {
                if (Member->GetClanId()!=Selection->GetClanId()) continue;
                auto Info=SNew(SVerticalBox);
                auto Nameplate=Label(Member->NamePlate(),16,Member->IsYoung()?Blue:Cream);
                Nameplate->SetAutoWrapText(true);
                Info->AddSlot().AutoHeight()[Nameplate];
                Info->AddSlot().AutoHeight().Padding(0,3,0,0)[Live(Member)];
                const FName Key(*FString::Printf(TEXT("Observe_%d"),Member->GetTagNumber()));
                auto Link=Button(FString::Printf(TEXT("Observe · %d"),Member->GetRecordCount()),Key,false);
                Members->AddSlot().AutoHeight().Padding(0,2)[Plate(Pair(Info,Link),Recess,8)];
            }
            Add(SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1.17f).Padding(0,0,9,0)[Clans]
                +SHorizontalBox::Slot().FillWidth(1).Padding(9,0,0,0)[Members]);
        }
        auto Guide=Label(ABasinAnimal::Distribution(GetWorld(),WildlifeTab),14,Cream);
        Guide->SetAutoWrapText(true);
        Add(Pair(Label(TEXT("Habitat and activity"),15,Amber),
            Label(TEXT("Groups rotate when the guide closes."),14,Mist)));
        Add(Plate(Guide,Umber,10));
        if (!Leaders.IsEmpty())
            Add(Label(WildlifeTab=="FieldBeasts"?TEXT("Approach on foot to trigger a warning. Keep clear of hostile creatures."):
                TEXT("Choose Members or Group. Time continues while observing. Records last one session."),14,Mist));
    }
    if (Page=="Stock")
    {
        Caption=TEXT("Warehouse ledger");
        Meter(TEXT("Occupied slots"),Stock->GetUsedCapacity(),Stock->GetCapacity(),Amber);
        auto Tabs=SNew(SHorizontalBox);
        for (auto K : {FName("All"),FName("Seed"),FName("Harvest"),FName("Water"),FName("Food"),FName("Combat")})
        {
            const TCHAR* Title=K=="All"?TEXT("All"):K=="Seed"?TEXT("Seeds"):K=="Harvest"?TEXT("Crops"):
                K=="Water"?TEXT("Water"):K=="Food"?TEXT("Food"):TEXT("Gear");
            Tabs->AddSlot().FillWidth(1.f).Padding(1,0)[Button(Title,K,Filter==K || (K=="All" && Filter.IsNone()))];
        }
        Add(Tabs);
        Add(Pair(Stamp(TEXT("Item")),Stamp(TEXT("On hand"))));
        int32 Index=0;
        for (const auto& E:Stock->GetEntries(Filter,true))
        {
            if (E.ResourceId=="Materials") continue;
            const auto Name=E.DisplayName.IsEmpty()?E.ResourceId.ToString():E.DisplayName.ToString();
            const auto Color=E.Category=="Water"?Blue:E.Category=="Combat"?Amber:Leaf;
            auto Tile=SNew(SHorizontalBox);
            Row(Tile,Greyline::Mark(E.Category,23,Color));
            Row(Tile,SNew(SBox).Padding(FMargin(12,0))[Label(Name,15,E.Quantity?Cream:Mist)]);
            if (E.Quantity>0 && (E.Category=="Food" || E.Category=="Harvest" || E.ResourceId=="Water"))
                Row(Tile,ActionKey(Label(TEXT("Pack 1"),14,Cream),FName(*(TEXT("Pack_")+E.ResourceId.ToString())),
                                   Umber,FMargin(9,3)));
            if (E.Quantity==0 && (E.ResourceId=="Seed_Carrot" || E.ResourceId=="Seed_Cabbage"))
                Row(Tile,ActionKey(Label(TEXT("Request 1"),14,Cream),
                    E.ResourceId=="Seed_Carrot"?FName("RequestCarrot"):FName("RequestCabbage"),Umber,FMargin(9,3)));
            Add(Plate(Pair(Tile,Label(FString::Printf(TEXT("%02d"),E.Quantity),16,E.Quantity?Cream:Quiet)),
                Index++%2==0?Recess:Ink,6));
        }
        if (!Index) Add(Label(TEXT("No entries in this section."),14,Mist));
        Add(Divider());
        Add(Label(Filter=="Seed" ? TEXT("Out of carrot or cabbage seeds? Request one here.")
            : TEXT("Pack one serving to eat, drink or water a bed. Materials travel with you."),13,Mist));
    }
    if ((Page=="Summary" || Page=="Pause") && Rules && Season)
    {
        Caption=Page=="Pause"?TEXT("Shift paused"):Season->Result=="Recovered"?TEXT("Reserve restored"):TEXT("Recovery incomplete");
        Add(Label(FString::Printf(TEXT("DAY %02d     Score     %d"),Season->Day,Season->Score),20,Amber));
        Add(Label(FString::Printf(TEXT("Harvest %d    Builds %d    Jobs %d"),Season->Harvested,Season->Facilities,Season->Jobs)));
        if (Page=="Pause") Add(Button(TEXT("Resume"),"Rate1",true));
        Add(Button(TEXT("Restart and clear this session"),"Restart"));
    }
    if (Page=="Crew" && Dispatch)
    {
        Caption=TEXT("Crew dispatch");
        if (Dispatch->Crew.IsEmpty()) Add(Label(TEXT("Waiting for farm navigation"),15,Amber));
        for (auto Weak:Dispatch->Crew)
        {
            if (auto* Worker=Weak.Get())
            {
                auto* Work=Worker->Work.Get();
                const auto Phase=Work->Phase;
                const TCHAR* Status=Phase=="Idle"?TEXT("Idle"):
                    Phase=="ToSite"?TEXT("To site"):Phase=="Work"?TEXT("Working"):TEXT("Returning");
                Add(Plate(Pair(Label(FString::Printf(TEXT("W-%02d      %s"),Worker->Number,Status),15,Cream),
                    Button(TEXT("Locate"),FName(*FString::Printf(TEXT("Locate%d"),Worker->Number)))),Recess,8));
                if (Phase=="Work") Meter(TEXT("Progress"),100*Work->Elapsed/Work->Duration,100,Leaf);
            }
        }
        if (Bed && Dispatch->Queue.ContainsByPredicate([Bed](const auto& O){return O.Bed.Get()==Bed;}))
            Add(Label(FString::Printf(TEXT("Bed %02d busy    /    Finish or cancel the current job"),Bed->BedID),14,Mist));
        else if (Bed)
        {
            Add(Label(FString::Printf(TEXT("Dispatch to bed %02d"),Bed->BedID),15,Amber));
            auto Options=SNew(SHorizontalBox);
            for (FName K:{FName("Carrot"),FName("Cabbage"),FName("Irrigate"),FName("Collect"),FName("Upgrade"),FName("Repair")})
                if (Bed->AcceptsWork(K))
                    Row(Options,Button(UFarmDispatch::Title(K),FName(*(TEXT("Job")+K.ToString()))));
            Add(Options);
            for (const auto& Crop:ASeedLab::Crops)
                if (Bed->AcceptsWork(Crop.Row))
                    Add(Button(UFarmDispatch::Title(Crop.Row),FName(*(TEXT("Job")+Crop.Row.ToString()))));
        }
        else Add(Label(TEXT("Select a bed to assign work. Pick build sites in Build."),14,Mist));
        if (!Dispatch->Last.IsEmpty()) Add(Label(Dispatch->Last,14,Amber));
        for (const auto& Order:Dispatch->Queue)
        {
            FString Who=Order.Assigned.IsValid()?FString::Printf(TEXT("W-%02d"),Order.Assigned->Number):FString(TEXT("Queued"));
            FString Where=Order.Bed.IsValid()?FString::Printf(TEXT("Bed %02d"),Order.Bed->BedID):FString(TEXT("Site"));
            Add(Pair(Label(FString::Printf(TEXT("#%02d   %s   /   %s   /   %s"),Order.Id,*Who,*Where,*UFarmDispatch::Title(Order.Kind))),
                Button(TEXT("Cancel"),FName(*FString::Printf(TEXT("Cancel%d"),Order.Id)))));
        }
    }
    if (Page=="Help")
    {
        Caption=TEXT("Keyboard and mouse controls");
        auto GuideText=[](const TCHAR* Text,FLinearColor Tint=Cream)
        {
            auto Line=Label(Text,14,Tint);
            Line->SetAutoWrapText(true);
            return Line;
        };
        auto Chapter=[&](const TCHAR* Title)
        {
            Add(Divider()); Add(Stamp(Title,Amber,12));
        };
        auto CommandRow=[&](const TCHAR* Keys,const TCHAR* Action)
        {
            auto Entry=SNew(SHorizontalBox);
            Entry->AddSlot().AutoWidth().Padding(0,0,10,0)[SNew(SBox).WidthOverride(175)[GuideText(Keys,Blue)]];
            Entry->AddSlot().FillWidth(1)[GuideText(Action)];
            Add(Entry);
        };
        Add(Plate(GuideText(TEXT("Scroll for more controls. Press Esc, right-click or select Close to play. To read this again, select Guide at the bottom of the farm view.")),Recess,12));

        Chapter(TEXT("Farm view"));
        CommandRow(TEXT("Left click"),TEXT("Select a bed, well or building to see its actions."));
        CommandRow(TEXT("Right click"),TEXT("Walk to a spot on the ground or use an object."));
        CommandRow(TEXT("E"),TEXT("Use the selected object. On a bed, plant, water or harvest according to the crop's stage."));
        CommandRow(TEXT("Mouse wheel"),TEXT("Zoom in or out over the farm."));
        CommandRow(TEXT("V"),TEXT("Switch to the shoulder view. Press V again to return to the farm view."));
        CommandRow(TEXT("G"),TEXT("Enter first person. Press G again to return to your previous view."));
        Add(GuideText(TEXT("Check Recovery for your harvest and construction goals. Use Pause or choose 1x, 2x or 4x at the top of the screen."),Mist));

        Chapter(TEXT("On foot"));
        CommandRow(TEXT("WASD"),TEXT("Move. Hold Left Shift to sprint."));
        CommandRow(TEXT("Mouse"),TEXT("Look around in first person. In shoulder view, drag with the middle button or use the arrow keys."));
        CommandRow(TEXT("Hold Ctrl"),TEXT("Crouch. Release to stand when there is room overhead."));
        CommandRow(TEXT("Space"),TEXT("Jump. Hold W and press Space near a low wall to vault."));
        CommandRow(TEXT("E"),TEXT("Face a target to inspect it, take supplies or operate a gate. Stand on a lift pad to use the lift."));
        CommandRow(TEXT("K"),TEXT("Put on or remove your half mask."));

        Chapter(TEXT("Backpack and supplies"));
        CommandRow(TEXT("B or middle click"),TEXT("Open or close your pack. Select a weapon slot to change its assignment, or select food or water to use it."));
        CommandRow(TEXT("1 or 2 with food"),TEXT("While holding food, water or a harvest, press 1 to eat or drink one serving. Press 2 to pack the rest."));
        CommandRow(TEXT("H"),TEXT("Use a medkit when injured. Finish reloading first."));
        Add(GuideText(TEXT("Sprinting uses more food and water than walking. Slow down to recover stamina. If either supply falls to 25 or less, stamina drops and recovers more slowly. At 10 or less, you lose health."),Mist));

        Chapter(TEXT("Weapons"));
        CommandRow(TEXT("1 or 2"),TEXT("Draw the carbine or rocket launcher by default. Press the same key to holster. Scroll to switch slots."));
        CommandRow(TEXT("Right click"),TEXT("Raise or lower the sights. Starting a sprint lowers them."));
        CommandRow(TEXT("Left click"),TEXT("Fire or strike. Hold to repeat with the carbine or laser. With a knife, you interact first if a target is in reach."));
        CommandRow(TEXT("R"),TEXT("Reload or vent a warm laser. An overheated laser must cool down first."));
        Add(GuideText(TEXT("Shoot through intact glass to break it, then press E to take supplies. Keep clear of rocket impacts. The blast can hurt you."),Mist));

        Chapter(TEXT("Crops and construction"));
        CommandRow(TEXT("Stock"),TEXT("Select Pack 1 to take a serving or bottle. Under Seeds, select Request 1 if you run out of carrot or cabbage seeds."));
        CommandRow(TEXT("Water"),TEXT("Use one bottle from your pack at planting and another at 50% growth. Dry crops wait. The well holds utility water."));
        CommandRow(TEXT("Harvest"),TEXT("Select Harvest on a ripe bed or press E. Free your hand with 1 or 2 before picking the next crop."));
        CommandRow(TEXT("U"),TEXT("Fit a greenhouse to the selected bed for 3 materials."));
        CommandRow(TEXT("I"),TEXT("Preview a shelter on open farm ground."));
        CommandRow(TEXT("T"),TEXT("Preview a machine gun sentry. Press again to switch between machine gun and laser."));
        CommandRow(TEXT("Left click"),TEXT("Confirm a clear building site. Right-click or press Esc to cancel placement."));
        Add(GuideText(TEXT("Select a bed and choose Assign crew to delegate work. Check Hazards for damage and repairs."),Mist));

        Chapter(TEXT("Driving and aircraft"));
        CommandRow(TEXT("F"),TEXT("Board near a door. To exit, stop, land if needed and leave space beside the vehicle."));
        CommandRow(TEXT("G"),TEXT("Switch between the cabin and chase camera."));
        CommandRow(TEXT("WASD"),TEXT("Drive, reverse and steer. Hold Space to brake on the ground."));
        CommandRow(TEXT("Mouse + left click"),TEXT("Aim and fire the tank or aircraft weapon."));
        CommandRow(TEXT("VTOL"),TEXT("Hold Space to climb, Left Ctrl to descend or Left Shift to brake."));
        Add(GuideText(TEXT("Look west of the south gate road for the tank and east for the VTOL. In town, look for bikes and intact cars, taxis, vans or buses. Burned wrecks cannot be driven."),Mist));

        Chapter(TEXT("Jetpack"));
        CommandRow(TEXT("J"),TEXT("Start the jetpack or cut thrust. Cutting thrust in the air makes you fall. Falls over 3 m can injure you."));
        CommandRow(TEXT("WASD"),TEXT("Fly in the direction of your view. Hold Left Shift to boost."));
        CommandRow(TEXT("1–5 or wheel"),TEXT("Choose a cruise speed from 8 to 90 m/s."));
        CommandRow(TEXT("Space / Ctrl"),TEXT("Hold Space to climb. Hold Ctrl to descend until you land and the jetpack shuts off."));

        Chapter(TEXT("Around Greyline"));
        CommandRow(TEXT("Seed lab"),TEXT("Find samples near the water tank, north gate depot and northeast overpass. Register them at the hatch south of the fields, then use the analyzer inside."));
        CommandRow(TEXT("Base"),TEXT("Expand storage at the depot, rest in the residence or visit Joy at the medical center for free treatment."));
        CommandRow(TEXT("Old Basin"),TEXT("Follow route 04 south. Use E on gates, valves and altars, or to counter an attack when prompted."));
    }
    if (Page=="Build")
    {
        Caption=TEXT("Construction");
        const int32 Materials=Stock->GetQuantity("Materials");
        auto Project=[&](const FString& Title,const TCHAR* Verb,FName Action,int32 Cost)
        {
            auto Entry=SNew(SHorizontalBox);
            Entry->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Label(Title,15)];
            Entry->AddSlot().AutoWidth().VAlign(VAlign_Center)[Greyline::Mark("Material",20,Materials>=Cost?Mist:Amber)];
            Entry->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8,0)[SNew(SBox).WidthOverride(132)
                [Label(FString::Printf(TEXT("%d materials"),Cost),14,Materials>=Cost?Mist:Amber)]];
            Entry->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(125)[Button(Verb,Action,Action=="Place")]];
            Add(Plate(Entry,Recess,6));
        };
        Add(Pair(Stamp(TEXT("Farm works")),Label(Total,14,Cream)));
        const auto* Buildings=GetWorld()->GetSubsystem<UFarmBuildingSubsystem>();
        const int32 ShelterCost=Buildings?Buildings->GetBuildCost("Shelter"):0;
        Project(TEXT("Shelter"),TEXT("Place"),"Place",ShelterCost);
        Project(TEXT("Shelter by crew"),TEXT("Assign"),"Contract",ShelterCost);
        Project(TEXT("Greenhouse    +25% growth"),TEXT("Install"),"Upgrade",UFarmBuildingSubsystem::GreenhouseCost);
        if (const auto* Guard=ANightWatch::Find(GetWorld()))
        {
            Add(Divider());
            Add(Pair(Stamp(TEXT("Night watch"),Amber),Label(TEXT("20:00     22:00     00:00"),14)));
            Project(TEXT("Machine gun"),TEXT("Place"),"WatchMG",AWatchGun::Cost(false));
            Project(TEXT("Laser sentry"),TEXT("Place"),"WatchBeam",AWatchGun::Cost(true));
            if (const auto* North=Guard->GetFarmGate(true))
            {
                Project(FString::Printf(TEXT("South gate     %d%%"),FMath::CeilToInt(Guard->GetGateHealth())),TEXT("Repair"),"RepairGate",2);
                Project(FString::Printf(TEXT("North gate     %d%%"),FMath::CeilToInt(North->GetIntegrity())),TEXT("Repair"),"RepairNorthGate",2);
                Add(Label(TEXT("Gates close at 20:00. Use E at a panel for 12 seconds of access."),14,Mist));
            }
            else Project(FString::Printf(TEXT("Gate     %d%%"),FMath::CeilToInt(Guard->GetGateHealth())),TEXT("Repair"),"RepairGate",2);
            Add(Label(TEXT("Sentries have unlimited ammo. Press T to switch types."),14,Mist));
        }
        Add(Label(TEXT("Right click to cancel placement."),14,Mist));
    }
    if (Page=="Defense" && Hazards)
    {
        Caption=TEXT("Hazard watch");
        auto Status=Label(Advisory,16,Active?Amber:Leaf);
        if (Active)
        {
            // Don't rebuild the scrolling list while a player is clicking repair.
            Status->SetText(TAttribute<FText>::CreateLambda([Weak=TWeakObjectPtr<UFarmDisasterSubsystem>(Hazards)]()
            {
                if (!Weak.IsValid()) return FText::GetEmpty();
                return FText::FromString(FString::Printf(TEXT("%s active    /    %d min left"),
                    Greyline::HazardTitle(Weak->GetActiveType()),Weak->GetMinutesLeft()));
            }));
        }
        Add(Pair(Status,Label(FString::Printf(TEXT("Materials   %d"),Stock->GetQuantity("Materials")),15)));
        const TCHAR* Advice=Risk=="AcidRain"?TEXT("Greenhouses block acid rain. Shelters reduce nearby damage."):
            Risk=="Sandstorm"?TEXT("Shelters block sandstorms. Greenhouses protect beds."):
            Risk=="Radiation"?TEXT("Shelters and greenhouses reduce radiation damage."):
            TEXT("Damaged facilities need repairs.");
        Add(Label(Advice,14,Mist));
        Add(Label(Message.IsEmpty()?TEXT("1 material repairs up to 40 durability."):Message,14,Amber));
        auto FacilityRow=[&](AActor* Facility,const FString& Name)
        {
            const float Hp=Hazards->GetDurability(Facility);
            if (Hp<0) return;
            const FLinearColor Color=Hp>=100?Leaf:Hp>30?Amber:FLinearColor(1.f,.24f,.16f);
            TSharedRef<SHorizontalBox> Line=SNew(SHorizontalBox);
            auto Cell=[&](float Width,TSharedRef<SWidget> Content)
            {
                Line->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(Width)[Content]];
            };
            Cell(108,Label(Name,15));
            Cell(148,Label(Protection(*Hazards,Facility,Risk),14,Mist));
            Cell(69,Label(Hp>0?FString::Printf(TEXT("%.0f"),Hp):FString(TEXT("Offline")),15,Color));
            Line->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,18,0)
                [SNew(SBox).HeightOverride(7)[SNew(SProgressBar).Style(&Gauge()).Percent(Hp/100.f).FillColorAndOpacity(Color)]];
            Cell(89,SNew(SButton).ButtonStyle(&KeyStyle()).IsFocusable(false).ContentPadding(FMargin(8,5))
                .IsEnabled(Hp<100).HAlign(HAlign_Center).ButtonColorAndOpacity(Hp<100?Amber:Umber)
                .OnClicked_Lambda([Weak=TWeakObjectPtr<UFarmTerminal>(this),Item=TWeakObjectPtr<AActor>(Facility)]()
                {
                    if (Weak.IsValid() && Weak->GetPage()=="Defense") Weak->RepairFacility(Item.Get());
                    return FReply::Handled();
                })[Label(Hp<100?TEXT("Repair"):TEXT("Intact"),14,Hp<100?Ink:Leaf)]);
            Add(Plate(Line,Recess,6));
        };
        TArray<APlantBed*> Beds;
        for (TActorIterator<APlantBed> It(GetWorld()); It; ++It) Beds.Add(*It);
        Beds.Sort([](const APlantBed& A,const APlantBed& B){ return A.BedID<B.BedID; });
        for (auto* B:Beds) FacilityRow(B,FString::Printf(TEXT("Bed %02d"),B->BedID));
        for (TActorIterator<AHandPump> It(GetWorld()); It; ++It) FacilityRow(*It,TEXT("Well"));
        int32 Number=0;
        for (TActorIterator<AFarmBuilding> It(GetWorld()); It; ++It)
            FacilityRow(*It,FString::Printf(TEXT("Shelter %02d"),++Number));
        Add(Button(TEXT("View storage"),"Stock"));
    }
    if (Page=="Inspect")
    {
        const float Hp=Hazards?Hazards->GetDurability(Target.Get()):-1.f;
        if (Hp>=0)
        {
            Meter(TEXT("Durability"),Hp,100,Hp<100?Amber:Leaf);
            if (!Risk.IsNone())
                Add(Pair(Label(HazardTitle(Risk),14,Mist),Label(Protection(*Hazards,Target.Get(),Risk),14,Leaf)));
            if (Hp<100) Add(Button(TEXT("Repair    /    1 material    +40"),"Repair",Hp<=0));
        }
        if (Target.IsValid() && Target->IsA<AFarmBuilding>())
        {
            Caption=TEXT("Shelter");
            Add(Label(Hp>0?TEXT("Protects nearby beds and wells"):TEXT("Repair to restore protection"),14,Mist));
            Add(Button(TEXT("View protection"),"Defense"));
        }
        if (auto* P=Cast<AHandPump>(Target.Get()))
        {
            Caption=TEXT("Hand pump");
            Meter(TEXT("Well reserve"),P->GetCurrentWater(),P->GetMaxWater(),Blue);
            if (P->GetDurability()<=0) Add(Label(TEXT("Broken"),16,Amber));
            else Add(Button(TEXT("Pump    E"),"Press",true));
            Add(Label(TEXT("Use bottled water on crops"),14,Mist));
        }
        if (auto* B=Cast<APlantBed>(Target.Get()))
        {
            Caption=FString::Printf(TEXT("Planting bed %02d"),B->BedID);
            const auto* Kit=PC->GetExpeditionLoadout();
            if (Kit && Kit->GetHeldCount()>0)
            {
                const FName Held=Kit->GetHeldItem();
                Add(Label(FString::Printf(TEXT("In hand    %s × %d"),*Stock->ResourceLabel(Held),Kit->GetHeldCount()),15,Amber));
                auto Choices=SNew(SHorizontalBox);
                Choices->AddSlot().FillWidth(1).Padding(0,0,3,0)[Button(Held=="Water"?TEXT("1   Drink"):TEXT("1   Eat"),"UseHeld")];
                Choices->AddSlot().FillWidth(1).Padding(3,0,0,0)[Button(TEXT("2   Pack"),"PackHeld",true)];
                Add(Choices);
            }
            else if (auto* Plant=B->CurrentPlant.Get())
            {
                Add(Label(Stock->ResourceLabel(Plant->GetConfig().HarvestItemId),20,Leaf));
                Meter(Plant->IsMature()?TEXT("Ripe"):TEXT("Growth"),Plant->GetProgress()*100,100,Leaf);
                if (Plant->IsMature()) Add(Button(TEXT("Harvest    E"),"Collect",true));
                else
                {
                    const int32 Bottles=Kit?Kit->GetCarryQuantity("Water"):0;
                    Add(Label(FString::Printf(TEXT("Watered  %d/2    ·    Pack  %d bottles"),B->GetWaterings(),Bottles),14,Blue));
                    if (B->NeedsWater()) Add(Button(TEXT("Water    /    1 bottle"),"Irrigate",true));
                    else Add(Label(B->GetWaterings()<2?TEXT("Water again at 50% growth"):TEXT("Watering complete"),14,Mist));
                }
            }
            else
            {
                auto Seeds=SNew(SHorizontalBox);
                Seeds->AddSlot().FillWidth(1).Padding(0,0,3,0)[Button(TEXT("Plant carrot"),"Carrot")];
                Seeds->AddSlot().FillWidth(1).Padding(3,0,0,0)[Button(TEXT("Plant cabbage"),"Cabbage")];
                Add(Seeds);
                for (const auto& Crop:ASeedLab::Crops)
                    if (ASeedLab::Unlocked(GetWorld(),Crop.Row))
                        Add(Button(FString(TEXT("Plant "))+Crop.Name,Crop.Row));
            }
            if (B->FindComponentByClass<UGreenhouseCoverComponent>()) Add(Label(TEXT("Greenhouse    +25% growth"),14,Leaf));
            else if (B->IsOperational()) Add(Button(TEXT("Fit greenhouse    3 materials"),"Upgrade"));
            else Add(Label(TEXT("Repair to fit a greenhouse"),14,Mist));
            Add(Button(TEXT("Assign crew"),"Crew"));
        }
    }
    if (Modal() && Page!="Summary" && Page!="Defense" && !Message.IsEmpty()) Add(Label(Message,14,Amber));
    const bool Small=Page=="Inspect";
    const FName Emblem=Small?(Bed?FName("Plant"):Target.IsValid() && Target->IsA<AHandPump>()?
        FName("Water"):FName("Dwelling")):Page;
    auto TitleBlock=SNew(SVerticalBox);
    TitleBlock->AddSlot().AutoHeight()[Stamp(Small?TEXT("Field inspection"):TEXT("Greyline Station    04"),Amber)];
    TitleBlock->AddSlot().AutoHeight()[Label(Caption,Small?18:22)];
    auto Header=SNew(SHorizontalBox);
    Row(Header,Greyline::Mark(Emblem,Small?32:42,Amber));
    Header->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(11,0)[TitleBlock];
    if (!Small) Row(Header,SNew(SBox).Padding(FMargin(0,0,22,0))[Greyline::Mark("Horizon",46,Blue)]);
    if (Page!="Summary") Row(Header,ActionKey(Stamp(TEXT("Close"),Mist,11),"Close",Umber,FMargin(11,8)));

    auto Panel=SNew(SVerticalBox);
    Panel->AddSlot().AutoHeight()[Header];
    Panel->AddSlot().AutoHeight().Padding(0,12,0,6)[Divider()];
    Panel->AddSlot().AutoHeight()[SNew(SBox).MaxDesiredHeight(Small?575:616)
        [SNew(SScrollBox)+SScrollBox::Slot()[List]]];
    const float Width=Page=="Clinic"?590:Page=="Wildlife"?1100:Small?407:Page=="Help"?815:760;
    auto Cover=SNew(SVerticalBox);
    Cover->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(.18f)[Divider(Amber,4)]
        +SHorizontalBox::Slot().FillWidth(.82f)[Divider(Rule,4)]];
    Cover->AddSlot().AutoHeight()[Plate(Panel,Ink,Small?16:21)];
    auto Window=SNew(SBox).WidthOverride(Width)[Plate(Cover,Rule,1)];
    if (Page=="Help")
    {
        // Keep the header and Close button visible even in a small game window.
        Put(HAlign_Fill,VAlign_Fill,FMargin(16),
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Window]);
    }
    else Put(Modal() && Page!="Clinic"?HAlign_Center:HAlign_Right,VAlign_Center,FMargin(24,Small?84:34),Window);
}
