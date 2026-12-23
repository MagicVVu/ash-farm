#include "FarmVRPanel.h"
#include "AshFarmInventorySubsystem.h"
#include "AshFarmWarehouse.h"
#include "CitySupplies.h"
#include "ExpeditionLoadout.h"
#include "FarmDisaster.h"
#include "FarmGate.h"
#include "FarmGameMode.h"
#include "FarmPlayerController.h"
#include "FarmSeason.h"
#include "Farmstead.h"
#include "FieldLedger.h"
#include "GreenhouseCoverComponent.h"
#include "HandPump.h"
#include "PlantBase.h"
#include "PlantBed.h"
#include "SeedLab.h"
#include "Brushes/SlateColorBrush.h"
#include "EngineUtils.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace FarmVRDisplay
{
    const FLinearColor Ink = FColor::FromHex("111C1CF9");
    const FLinearColor Recess = FColor::FromHex("1D2C2C");
    const FLinearColor Cream = FColor::FromHex("F4EAD3");
    const FLinearColor Amber = FColor::FromHex("EBA951");
    const FLinearColor Mist = FColor::FromHex("AFC3BA");
    const FLinearColor Blue = FColor::FromHex("83C4BF");
    constexpr int32 PageSize = 6;
    static_assert(2*UE_ARRAY_COUNT(ASeedLab::Crops)<=PageSize, "Reserve a pair of cells for each seed line");

    TSharedRef<STextBlock> Label(int32 Points, FLinearColor Tint, const TCHAR* Text = TEXT(""))
    {
        return SNew(STextBlock).Text(FText::FromString(Text)).ColorAndOpacity(Tint)
            .Font(FCoreStyle::GetDefaultFontStyle("Bold",Points))
            .OverflowPolicy(ETextOverflowPolicy::Ellipsis);
    }

    TSharedRef<SBorder> Plate(FLinearColor Tint, FMargin Pad, TSharedRef<SWidget> Content)
    {
        return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(Tint).Padding(Pad)[Content];
    }

    const FButtonStyle& ButtonStyle()
    {
        static const FButtonStyle Style = FButtonStyle()
            .SetNormal(FSlateColorBrush(FLinearColor(FColor::FromHex("2C403E"))))
            .SetHovered(FSlateColorBrush(FLinearColor(FColor::FromHex("40716D"))))
            .SetPressed(FSlateColorBrush(FLinearColor(FColor::FromHex("80531D"))))
            .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,2,0,0));
        return Style;
    }
}

struct FFarmVRReadout
{
    Farmstead::FStation Source;
    Farmstead::EClinicReply Reply = Farmstead::EClinicReply::Welcome;
    int32 Destination = INDEX_NONE;
    bool bProvisions = false;
    TSharedPtr<STextBlock> Status, Heading, Capacity, Note;
    TSharedPtr<STextBlock> Values[FarmVRDisplay::PageSize];
    TSharedPtr<SVerticalBox> Actions;
    TArray<FName> BoundKeys;
};

bool UFarmVRPanel::BeginVisit(APawn* Pawn)
{
    if (!Readout) return false;
    Readout->Source = Farmstead::FindStation(Pawn);
    return Readout->Source.Kind != Farmstead::EStation::None;
}

void UFarmVRPanel::ClearContext()
{
    bLabSeeds = false;
    Feedback.Reset();
    StockPage = 0;
    if (!Readout) return;
    Readout->Source = {};
    Readout->bProvisions = false;
    Readout->Reply = Farmstead::EClinicReply::Welcome;
    Readout->Destination = INDEX_NONE;
}

bool UFarmVRPanel::StillInRange(APawn* Pawn) const
{
    return Readout && (Readout->Source.Kind == Farmstead::EStation::None ||
        Readout->Source == Farmstead::FindStation(Pawn));
}

bool UFarmVRPanel::VisitingClinic() const
{
    return Readout && Readout->Source.Kind == Farmstead::EStation::Clinic;
}

bool UFarmVRPanel::TravelRequested() const
{
    return Readout && Readout->Destination != INDEX_NONE;
}

bool UFarmVRPanel::TravelToFloor(APawn* Pawn)
{
    if (!TravelRequested()) return false;
    const int32 Floor = Readout->Destination;
    Readout->Destination = INDEX_NONE;
    if (Farmstead::Travel(Pawn, Readout->Source, Floor)) return true;
    Feedback = TEXT("Transfer blocked. Check the landing and try again.");
    FeedbackUntil = FPlatformTime::Seconds()+3.;
    return false;
}

static FString JoyResponse(Farmstead::EClinicReply Reply)
{
    using EReply = Farmstead::EClinicReply;
    switch (Reply)
    {
    case EReply::Healthy: return TEXT("You're in good health. No treatment needed.");
    case EReply::Treated: return TEXT("All patched up. Your health is back to 100.");
    case EReply::Busy: return TEXT("Finish reloading and I'll take another look.");
    case EReply::Talk: return TEXT("I listen to the radio on night duty. Do you?");
    case EReply::Radio: return TEXT("Tell me the next good song you hear.");
    case EReply::Quiet: return TEXT("Try the bed by the window upstairs. It's quiet.");
    default: return TEXT("Welcome back. I'm Joy. How are you feeling?");
    }
}

void UFarmVRPanel::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Readout.Reset();
}

TSharedRef<SWidget> UFarmVRPanel::RebuildWidget()
{
    using namespace FarmVRDisplay;
    Readout = MakeShared<FFarmVRReadout>();
    auto& UI = *Readout;
    UI.Status = Label(16, Cream);
    UI.Heading = Label(26, Cream);
    UI.Capacity = Label(18, Blue);
    UI.Note = Label(18, Amber);
    UI.Actions = SNew(SVerticalBox);
    auto Layout = SNew(SVerticalBox);
    Layout->AddSlot().AutoHeight().Padding(0,0,0,12)
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth()[Greyline::Mark("Harvest",34,Amber)]
        + SHorizontalBox::Slot().FillWidth(1).Padding(12,0).VAlign(VAlign_Center)
            [Label(18,Amber,TEXT("GREYLINE   /   04"))]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[UI.Status.ToSharedRef()]
    ];
    Layout->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(2)[Plate(Blue,0,SNullWidget::NullWidget)]];
    Layout->AddSlot().AutoHeight().Padding(0,9)
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1)[UI.Heading.ToSharedRef()]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[UI.Capacity.ToSharedRef()]
    ];
    auto Details = SNew(SVerticalBox);
    for (int32 I=0; I<PageSize; I+=2)
    {
        auto Line = SNew(SHorizontalBox);
        for (int32 Column=0; Column<2; ++Column)
        {
            auto& Cell = UI.Values[I+Column];
            Cell = Label(19,Column ? Mist : Cream);
            Line->AddSlot().FillWidth(1).Padding(8,0).VAlign(VAlign_Center)[Cell.ToSharedRef()];
        }
        Details->AddSlot().FillHeight(1)[Line];
    }
    Layout->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(147)[Plate(Recess,6,Details)]];
    Layout->AddSlot().AutoHeight().Padding(0,10)[UI.Note.ToSharedRef()];
    Layout->AddSlot().FillHeight(1)[UI.Actions.ToSharedRef()];
    Layout->AddSlot().AutoHeight().Padding(0,10,0,0)
        [Label(17,Mist,TEXT("Right trigger   Select          A   Toggle panel          B   Close"))];

    RefreshPanel(GetOwningPlayer<AFarmPlayerController>());
    return Plate(Ink,22,Layout);
}

void UFarmVRPanel::RefreshPanel(AFarmPlayerController* PC)
{
    using namespace FarmVRDisplay;
    if (!Readout || !IsValid(PC) || PC!=GetOwningPlayer() || !PC->GetGameInstance()) return;
    auto* Stock = PC->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    if (!Stock) return;
    AActor* Target = PC->GetSelectedFarmActor();
    auto& UI = *Readout;
    if (Subject.Get()!=Target || Subject.IsStale())
    {
        Subject = Target;
        UI.bProvisions = false;
        StockPage = 0;
        bLabSeeds = false;
        Feedback.Reset();
        UI.BoundKeys.Reset();
        UI.Actions->ClearChildren();
    }
    const auto* Kit = PC->GetExpeditionLoadout();
    const auto* Season = PC->GetWorld()->GetGameState<AFarmSeason>();
    FString Status = Season ? FString::Printf(TEXT("D%d  %02d:%02d"),Season->Day,Season->Minute/60,Season->Minute%60) : FString();
    if (Kit) Status += FString::Printf(TEXT("   HP %d   Food %d   Water %d   STA %d"),
        FMath::CeilToInt(Kit->GetHealth()), FMath::CeilToInt(Kit->GetHunger()),
        FMath::CeilToInt(Kit->GetThirst()), FMath::CeilToInt(Kit->GetStamina()));
    UI.Status->SetText(FText::FromString(Status));
    UI.Capacity->SetText(FText::FromString(FString::Printf(TEXT("Depot   %d / %d"),Stock->GetUsedCapacity(),Stock->GetCapacity())));

    FString Heading, Hint, Values[PageSize];
    TArray<FName> Keys;
    TArray<FString> Titles;
    auto Key = [&](FName Id, const TCHAR* Title)
    {
        Keys.Add(Id);
        Titles.Add(Title);
    };
    if (Season && !Season->Result.IsNone())
    {
        Heading = Season->Result=="Recovered" ? TEXT("Farm recovered") : TEXT("Season ended");
        Values[0] = FString::Printf(TEXT("Harvest   %d"),Season->Harvested);
        Values[1] = FString::Printf(TEXT("Facilities   %d"),Season->Facilities);
        Values[2] = FString::Printf(TEXT("Jobs   %d"),Season->Jobs);
        Values[3] = FString::Printf(TEXT("Score   %d"),Season->Score);
        Hint = TEXT("Start a new season to reset the farm.");
        Key("Restart",TEXT("Start new season"));
    }
    else if (VisitingClinic())
    {
        Heading = TEXT("Medical center   /   Joy");
        Values[0] = TEXT("Ground floor");
        Values[1] = TEXT("Walk-in care");
        Values[2] = TEXT("Treatment   Free");
        Values[3] = TEXT("No medkit required");
        Values[4] = Kit && Kit->GetHealth()<100.f ? TEXT("Injured") : TEXT("Full health");
        Values[5] = Kit ? FString::Printf(TEXT("HP   %d / 100"),FMath::CeilToInt(Kit->GetHealth())) : FString();
        Hint = JoyResponse(UI.Reply);
        Key("Treat",TEXT("Treatment"));
        Key("Talk",TEXT("Night shift"));
        Key("Radio",TEXT("I like the radio"));
        Key("Quiet",TEXT("I prefer quiet"));
    }
    else if (UI.Source.Kind != Farmstead::EStation::None)
    {
        const auto* Block = UI.Source.Building;
        const int32 Count = Block ? Block->Floors : 2;
        Heading = !Block ? TEXT("Command tower") :
            Block->Research() ? TEXT("Research center") :
            Block->North == -450 ? TEXT("Communications") :
            Block->North == -2460 ? TEXT("Residences") : TEXT("Medical center");
        Values[0] = FString::Printf(TEXT("Floor   %02d / %02d"), UI.Source.Floor+1, Count);
        Values[1] = TEXT("Lift online");
        Values[2] = !Block ? (UI.Source.Floor ? TEXT("Command deck") : TEXT("Lobby")) : TEXT("East district");
        Values[3] = Block && Block->North==-4540 ? TEXT("Joy   /   Floor 01") : TEXT("Step off to exit");
        Hint = TEXT("Select a destination. Stay on the pad until arrival.");
        for (int32 I=0; I<Count; ++I)
        {
            if (I == UI.Source.Floor) continue;
            const FString Title = Block ? FString::Printf(TEXT("Floor %02d"),I+1) :
                (I ? TEXT("Go to command deck") : TEXT("Return to lobby"));
            Key(FName(*FString::Printf(TEXT("Deck%d"),I)),*Title);
        }
    }
    else if (auto* Bed = Cast<APlantBed>(Target))
    {
        Heading = FString::Printf(TEXT("Planting bed %02d"),Bed->BedID);
        Values[0] = FString::Printf(TEXT("Moisture   %.0f / %.0f"),Bed->GetMoisture(),Bed->MaxMoisture);
        Values[1] = FString::Printf(TEXT("Fertility   %.0f / %.0f"),Bed->GetSoilFertility(),Bed->MaxFertility);
        Values[2] = FString::Printf(TEXT("Soil   %.0f C     Rad %.0f"),Bed->Temperature,Bed->RadiationLevel);
        Values[3] = FString::Printf(TEXT("Durability   %.0f%%"),Bed->GetDurability());
        const auto* Plant = Bed->CurrentPlant.Get();
        const bool Covered = Bed->FindComponentByClass<UGreenhouseCoverComponent>()!=nullptr;
        Values[4] = Plant ? FString::Printf(TEXT("%s   %.0f%%"),*Stock->ResourceLabel(Plant->GetConfig().HarvestItemId),
            FMath::FloorToFloat(100.f*Plant->GetProgress())) : TEXT("No crop planted");
        Values[5] = Covered ? TEXT("Greenhouse") : TEXT("Open field");
        Hint = TEXT("Repair this bed to resume production.");
        // Estate harvests do not unlock their seed lines. Give research its own
        // page so repair, cover and watering stay large enough for a controller.
        if (Plant || !Bed->IsOperational()) bLabSeeds = false;
        if (bLabSeeds)
        {
            Heading = FString::Printf(TEXT("Lab seeds   /   Bed %02d"),Bed->BedID);
            Hint = TEXT("Analyze samples at the lab. Replace depleted seeds there.");
            int32 Cell = 0;
            for (const auto& Crop : ASeedLab::Crops)
            {
                const bool Unlocked = ASeedLab::Unlocked(PC->GetWorld(),Crop.Row);
                const int32 Count = Stock->GetQuantity(Crop.Seed());
                Values[Cell++] = Crop.Name;
                Values[Cell++] = Unlocked ? FString::Printf(TEXT("Seeds   %d"),Count) : Crop.Site;
                if (Unlocked && Count>0) Key(Crop.Row,*FString::Printf(TEXT("Plant %s"),Crop.Name));
            }
            Key("FieldCare",TEXT("Back to bed"));
        }
        else if (Bed->IsOperational())
        {
            Hint = TEXT("Water draws up to 25 units from a working well.");
            if (!Plant)
            {
                Key("Carrot",TEXT("Plant carrot"));
                Key("Cabbage",TEXT("Plant cabbage"));
                Key("LabSeeds",TEXT("Lab seeds"));
            }
            else if (Plant->IsMature()) Key("Harvest",TEXT("Harvest"));
            Key("Irrigate",TEXT("Water"));
            if (!Covered) Key("Cover",TEXT("Cover / 3 wood"));
        }
        if (!bLabSeeds && Bed->GetDurability()<100) Key("Repair",TEXT("Repair / 1 wood"));
    }
    else if (auto* Lab = Cast<ASeedLab>(Target))
    {
        const bool Field = Lab->SiteIndex!=INDEX_NONE;
        const bool InReach = Lab->CanUse(PC);
        Heading = Field ? TEXT("Sample cache") : Lab->bHatch ? TEXT("Sample intake") : TEXT("Seed analysis");
        Hint = !InReach ? TEXT("Move closer to the station.") :
            Field ? TEXT("Take samples to the lab south of the fields.") :
            Lab->bHatch ? TEXT("Register samples here. Use the analyzer inside.") :
            TEXT("Analysis gives 3 seeds. Replace a depleted stock with 1.");
        int32 Cell = 0;
        for (int32 I=0; I<int32(UE_ARRAY_COUNT(ASeedLab::Crops)); ++I)
        {
            if (Field && Lab->SiteIndex!=I) continue;
            const auto& Crop = ASeedLab::Crops[I];
            const auto Stage = Lab->Stage(I);
            const bool Archived = Stage==ERecoveryStage::Archived;
            const int32 Count = Stock->GetQuantity(Crop.Seed());
            Values[Cell++] = Crop.Site;
            Values[Cell++] = Archived ? FString::Printf(TEXT("%s   /   %d seeds"),Crop.Name,Count) :
                Stage==ERecoveryStage::Field ? TEXT("In field") :
                Stage==ERecoveryStage::Carried ? TEXT("Bagged") : TEXT("Awaiting analysis");
            const FName Action = Lab->ActionFor(I);
            if (!InReach || Action.IsNone() || (Archived && Count>0)) continue;
            if (Field) Key(Action,TEXT("Collect sample"));
            else
            {
                const TCHAR* Verb = Archived ? TEXT("Replace") :
                    Stage==ERecoveryStage::Carried ? TEXT("Register") : TEXT("Analyze");
                Key(Action,*FString::Printf(TEXT("%s   %c"),Verb,Crop.Site[0]));
            }
        }
    }
    else if (auto* Well = Cast<AHandPump>(Target))
    {
        Heading = TEXT("Hand pump");
        Values[0] = FString::Printf(TEXT("Reserve   %.0f / %.0f"),Well->GetCurrentWater(),Well->GetMaxWater());
        Values[1] = FString::Printf(TEXT("Durability   %.0f%%"),Well->GetDurability());
        Values[2] = Well->GetDurability()>0 ? TEXT("Pump online") : TEXT("Pump offline");
        Values[3] = FString::Printf(TEXT("Timber   %d"),Stock->GetQuantity("Wood"));
        Values[4] = TEXT("Packed water");
        Values[5] = FString::Printf(TEXT("%d in depot"),Stock->GetQuantity("Water"));
        Hint = TEXT("Fill the reserve here. Select a bed to water it.");
        if (Well->GetDurability()>0) Key("Pump",TEXT("Pump water"));
        if (Well->GetDurability()<100) Key("Repair",TEXT("Repair / 1 wood"));
    }
    else if (auto* Gate = Cast<AFarmGate>(Target))
    {
        Heading = Gate->IsNorthGate() ? TEXT("North gate") : TEXT("South gate");
        Values[0] = FString::Printf(TEXT("Opening   %.0f%%"),100.f*Gate->GetOpenFraction());
        Values[1] = FString::Printf(TEXT("Integrity   %.0f%%"),Gate->GetIntegrity());
        Values[2] = Gate->IsObstructed() ? TEXT("Lane blocked") : Gate->CanPass() ? TEXT("Passable") : TEXT("Wait for clearance");
        Values[3] = FString::Printf(TEXT("Timber   %d"),Stock->GetQuantity("Wood"));
        Values[4] = TEXT("Night lockdown");
        Values[5] = TEXT("20:00 to 06:00");
        Hint = Gate->GetPrompt();
        if (Gate->GetIntegrity()>0) Key("Gate",TEXT("Operate gate"));
        if (Gate->GetIntegrity()<100) Key("GateRepair",TEXT("Repair / 2 wood"));
    }
    else if (UI.bProvisions && Kit)
    {
        const bool Depot = IsValid(Cast<AAshFarmWarehouse>(Target));
        Heading = Depot ? TEXT("Pack provisions") : TEXT("Eat and drink");
        Hint = Depot ? TEXT("Select a ration to take one from the depot.")
                     : TEXT("Select a ration to use one from your pack.");
        for (int32 I=0; I<FCitySupplyInfo::FoodSlots; ++I)
        {
            const auto& Item = FCitySupplyInfo::Get(ECitySupply(I));
            const int32 Count = Depot ? Stock->GetQuantity(Item.Id) : Kit->GetCarryQuantity(Item.Id);
            Values[I] = FString::Printf(TEXT("%s   x%d    +%d"),Item.Label,Count,Item.Restore);
            Key(Item.Id,Item.Label);
        }
        Values[5] = FString::Printf(TEXT("Medkits   %d"), Kit->GetMedkits());
        Key("Inventory",TEXT("Back"));
    }
    else
    {
        const bool Depot = IsValid(Cast<AAshFarmWarehouse>(Target));
        auto Entries = Stock->GetEntries();
        const int32 Pages = FMath::Max(1,FMath::DivideAndRoundUp(Entries.Num(),PageSize));
        StockPage %= Pages;
        Heading = Depot ? TEXT("Seed depot") : TEXT("Field inventory");
        if (Pages>1) Heading += FString::Printf(TEXT("   %d / %d"),StockPage+1,Pages);
        if (Entries.IsEmpty()) Values[0] = TEXT("Depot empty");
        for (int32 I=0; I<PageSize && Entries.IsValidIndex(I+PageSize*StockPage); ++I)
        {
            const auto& Item = Entries[I+PageSize*StockPage];
            Values[I] = FString::Printf(TEXT("%s   %d"),*Stock->ResourceLabel(Item.ResourceId),Item.Quantity);
        }
        Hint = Depot ? TEXT("Transfer supplies from your pack to the depot.")
                     : TEXT("Close to move. Left stick walks, right stick turns.");
        if (Depot) Key("Deposit",TEXT("Store pack"));
        if (Pages>1) Key("Next",TEXT("Next page"));
        if (Kit)
        {
            Key("Medkit",TEXT("Use medkit"));
            Key("Provisions",Depot ? TEXT("Pack rations") : TEXT("Eat and drink"));
        }
    }
    UI.Heading->SetText(FText::FromString(Heading));
    for (int32 I=0; I<PageSize; ++I) UI.Values[I]->SetText(FText::FromString(Values[I]));
    const bool Recent = !Feedback.IsEmpty() && FPlatformTime::Seconds()<FeedbackUntil;
    UI.Note->SetText(FText::FromString(Recent ? Feedback : Hint));

    // Keep hover and hit paths stable across clock ticks and growth updates.
    if (UI.BoundKeys==Keys) return;
    UI.BoundKeys = Keys;
    UI.Actions->ClearChildren();
    for (int32 Start=0; Start<Keys.Num(); Start+=3)
    {
        auto Row = SNew(SHorizontalBox);
        for (int32 I=Start; I<FMath::Min(Start+3,Keys.Num()); ++I)
        {
            Row->AddSlot().FillWidth(1).Padding(4,4)
            [
                // The rig forwards one press per trigger squeeze. A synthetic release
                // on tracking loss or focus loss must never commit a pending action.
                SNew(SButton).Tag(Keys[I]).ButtonStyle(&ButtonStyle()).IsFocusable(false)
                .ClickMethod(EButtonClickMethod::MouseDown)
                .HAlign(HAlign_Center).VAlign(VAlign_Center)
                .OnClicked_UObject(this,&UFarmVRPanel::ActivateKey,Keys[I])
                [Label(19,Cream,*Titles[I])]
            ];
        }
        UI.Actions->AddSlot().FillHeight(1)[Row];
    }
}

FReply UFarmVRPanel::ActivateKey(FName Action)
{
    auto* PC = GetOwningPlayer<AFarmPlayerController>();
    if (!Readout || !IsValid(PC) || !PC->GetPawn() || !PC->GetGameInstance() ||
        PC->IsDriving() || PC->IsJetpackActive() || PC->IsVaulting() ||
        Subject.IsStale() || Subject.Get()!=PC->GetSelectedFarmActor() || !Readout->BoundKeys.Contains(Action))
        return FReply::Handled();
    const auto* Season = PC->GetWorld()->GetGameState<AFarmSeason>();
    if (Season && !Season->Result.IsNone())
    {
        if (Action=="Restart")
            if (auto* Mode = PC->GetWorld()->GetAuthGameMode<AFarmGameMode>()) Mode->RestartSeason();
        return FReply::Handled();
    }
    if (PC->IsIncapacitated()) return FReply::Handled();
    auto* Target = Subject.Get();
    auto* Kit = PC->GetExpeditionLoadout();
    Feedback.Reset();
    if (VisitingClinic())
        Readout->Reply = Farmstead::ClinicAction(PC->GetPawn(), Action);
    else if (Readout->Source.Kind != Farmstead::EStation::None)
    {
        // Only a bound destination can reach this branch. The rig fades first
        // and Travel rechecks both ends before moving the physical capsule.
        if (!TravelRequested() && StillInRange(PC->GetPawn()))
            Readout->Destination = FCString::Atoi(*Action.ToString().RightChop(4));
    }
    else if (Action=="Next") ++StockPage;
    else if (Action=="Provisions" || Action=="Inventory")
        Readout->bProvisions = Action=="Provisions";
    else if (Readout->bProvisions && Kit)
    {
        if (auto* Depot = Cast<AAshFarmWarehouse>(Target))
            Feedback = Kit->PackProvision(Depot->GetInventory(),Action) ? TEXT("Added to pack.") : TEXT("Check depot stock and pack space.");
        else
            Feedback = Kit->ConsumeProvision(Action) ? TEXT("Used one ration.") : TEXT("Check your pack, reserves and reload status.");
    }
    else if (Action=="Medkit" && Kit)
        Feedback = Kit->UseMedkit() ? TEXT("Medkit used") : TEXT("Check health, medkits and reload status.");
    else if (Action=="Repair")
    {
        if (auto* Hazards = PC->GetWorld()->GetSubsystem<UFarmDisasterSubsystem>())
        {
            Hazards->Repair(Target);
            Feedback = Hazards->GetLastMessage();
        }
    }
    else if (auto* Lab = Cast<ASeedLab>(Target))
        Feedback = Lab->Act(PC,Action);
    else if (auto* Bed = Cast<APlantBed>(Target); Bed && Bed->IsOperational())
    {
        if (Action=="LabSeeds" || Action=="FieldCare")
            bLabSeeds = Action=="LabSeeds" && !Bed->CurrentPlant;
        else if (Action=="Carrot" || Action=="Cabbage" || ASeedLab::Unlocked(PC->GetWorld(),Action))
            Feedback = Bed->PlantSeed(Action) ? TEXT("Seeds planted") : TEXT("Check seed stock and bed.");
        else if (Action=="Harvest")
            Feedback = Bed->HarvestToWarehouse() ? TEXT("Harvest stored") : TEXT("Check ripeness and free space.");
        else if (Action=="Cover")
            Feedback = PC->UpgradeSelectedBed() ? TEXT("Greenhouse installed") : TEXT("Requires 3 timber and an open bed.");
        else if (Action=="Irrigate")
        {
            AHandPump* Source = nullptr;
            for (TActorIterator<AHandPump> It(PC->GetWorld()); It; ++It)
                if (It->GetDurability()>0 && It->GetCurrentWater()>0 && (!Source || It->GetDistanceTo(Bed)<Source->GetDistanceTo(Bed)))
                    Source = *It;
            const float Added = Source ? Source->WaterBed(Bed,25.f) : 0.f;
            Feedback = Added>0 ? FString::Printf(TEXT("Moisture   +%.1f"),Added) : TEXT("Check the well and soil capacity.");
        }
    }
    else if (auto* Well = Cast<AHandPump>(Target); Well && Action=="Pump")
    {
        const float Added = Well->PressPump();
        Feedback = Added>0 ? FString::Printf(TEXT("Water reserve   +%.0f"),Added) : TEXT("Pump full or offline.");
    }
    else if (auto* Gate = Cast<AFarmGate>(Target))
    {
        if (Action=="Gate" && Gate->GetIntegrity()>0) PC->InteractWithSelected();
        if (Action=="GateRepair")
            Feedback = Gate->Restore() ? TEXT("Gate restored") : TEXT("Repair requires 2 timber.");
    }
    else if (auto* Depot = Cast<AAshFarmWarehouse>(Target); Depot && Kit && Action=="Deposit")
    {
        const int32 Added = Kit->DepositAll(Depot->GetInventory());
        Feedback = Added>0 ? FString::Printf(TEXT("Stored %d units"),Added) : TEXT("Pack empty or depot full.");
    }
    FeedbackUntil = FPlatformTime::Seconds()+3.;
    RefreshPanel(PC);
    return FReply::Handled();
}
