#include "FarmVRPanel.h"
#include "FarmTouchGuide.h"
#include "FarmVRRig.h"
#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Character.h"
#include "ItemFoley.h"
#include "FieldPack.h"
#include "FarmBuildingSubsystem.h"
#include "NightWatch.h"
#include "TradeStation.h"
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
#include "Widgets/Layout/SScaleBox.h"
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

void UFarmVRRig::UpdateVitals(float Dt)
{
    using namespace FarmVRDisplay;
    const auto* Kit = PC->GetExpeditionLoadout();
    if (!bShowVitals || !CanPoint() || !Kit)
    {
        if (Vitals) Vitals->SetVisibility(false);
        VitalsRefresh = 0.f;
        return;
    }
    if (!PC->GetLocalPlayer()) return;
    if (!Vitals)
    {
        // A read-only panel below the left sight line. No focus, hit testing
        // or pause of locomotion. Allocate its render target only on first use.
        Vitals = NewObject<UWidgetComponent>(Player);
        Vitals->SetupAttachment(Eyes);
        const FVector Offset(86,-32,-13);
        Vitals->SetRelativeLocationAndRotation(Offset,(-Offset).Rotation());
        Vitals->SetDrawSize(FVector2D(456,302));
        Vitals->SetRelativeScale3D(FVector(.078));
        Vitals->SetWindowFocusable(false);
        Vitals->SetOnlyOwnerSee(true);
        Vitals->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Vitals->SetGenerateOverlapEvents(false);
        Vitals->SetCanEverAffectNavigation(false);
        Vitals->SetCastShadow(false);
        Vitals->SetManuallyRedraw(true);
        Vitals->RegisterComponent();
    }
    Vitals->SetVisibility(true);
    VitalsRefresh -= Dt;
    if (VitalsRefresh > 0.f) return;
    VitalsRefresh = .1f;
    // Reuse the last render target while the rounded readout is unchanged.
    const bool Laser = Kit->GetWeapon()==EFieldWeapon::Laser;
    const bool Venting = Laser && (Kit->IsReloading() || Kit->IsOverheated());
    const int32 Heat = Laser ? FMath::RoundToInt(100.f*(Venting ? Kit->GetServiceProgress() : Kit->GetHeat())) : 0;
    const TArray<int32,TInlineAllocator<12>> Current = {
        Kit->GetMedkits(), FMath::RoundToInt(Kit->GetHealth()), FMath::RoundToInt(Kit->GetStamina()),
        FMath::RoundToInt(Kit->GetMaxStamina()), FMath::RoundToInt(Kit->GetHunger()), FMath::RoundToInt(Kit->GetThirst()),
        int32(Kit->GetWeapon()), Kit->GetMagazine(), Kit->GetReserve(), Kit->IsReloading(), Kit->IsOverheated(), Heat
    };
    if (DisplayedVitals == Current) return;
    DisplayedVitals = Current;
    auto Rows = SNew(SVerticalBox);
    const FLinearColor Leaf(FColor::FromHex("B5D198")), Low(FColor::FromHex("FB906B"));
    auto Row = [&Rows](const TCHAR* Name, const FString& Number, FLinearColor Tint)
    {
        Rows->AddSlot().FillHeight(1).VAlign(VAlign_Center)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1)[Label(19,Cream,Name)]
            + SHorizontalBox::Slot().AutoWidth()[Label(19,Tint,*Number)]
        ];
    };
    auto Gauge = [&](const TCHAR* Name, float Value, float Max, FLinearColor Tint)
    {
        const float Fraction = FMath::Clamp(Value / Max,0.f,1.f);
        if (Fraction <= .25f) Tint = Low;
        Row(Name,FString::Printf(TEXT("%d / %d"),FMath::RoundToInt(Value),FMath::RoundToInt(Max)),Tint);
        Rows->AddSlot().AutoHeight().Padding(0,0,0,4)
        [
            Plate(Recess,0,SNew(SBox).HAlign(HAlign_Left)
                [SNew(SBox).WidthOverride(416*Fraction).HeightOverride(5)[Plate(Tint,0,SNullWidget::NullWidget)]])
        ];
    };
    Row(TEXT("GREYLINE   /   04"),FString::Printf(TEXT("Medkits   %d"),Kit->GetMedkits()),Amber);
    Gauge(TEXT("Health"),Kit->GetHealth(),100,Leaf);
    Gauge(TEXT("Stamina"),Kit->GetStamina(),Kit->GetMaxStamina(),Mist);
    Gauge(TEXT("Food"),Kit->GetHunger(),100,Amber);
    Gauge(TEXT("Water"),Kit->GetThirst(),100,Blue);
    FString Ammo = TEXT("Melee");
    if (Kit->GetCapacity())
        Ammo = FString::Printf(TEXT("%s%d  /  %d"),Kit->IsReloading()?TEXT("Reload   "):TEXT(""),
            Kit->GetMagazine(),Kit->GetReserve());
    else if (Laser)
        Ammo = FString::Printf(TEXT("%s  %d%%"),Venting ? TEXT("Vent") : TEXT("Heat"),Heat);
    const bool Locked = Kit->GetWeapon()==EFieldWeapon::Laser && Kit->IsOverheated();
    Row(*Kit->GetWeaponName(),Ammo,Locked || (Kit->GetCapacity() && !Kit->GetMagazine()) ? Low : Amber);
    Vitals->SetSlateWidget(Plate(Ink,FMargin(20,11),Rows));
    Vitals->RequestRedraw();
}

struct FFarmVRReadout
{
    Farmstead::FStation Source;
    Farmstead::EClinicReply Reply = Farmstead::EClinicReply::Welcome;
    int32 Destination = INDEX_NONE;
    int32 ProvisionPage = INDEX_NONE;
    TSharedPtr<SBox> Root;
    TSharedPtr<SWidget> Station;
    TSharedPtr<SWidget> Pack;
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

void UFarmVRPanel::ShowConstruction()
{
    bConstruction=true;
    RefreshPanel(GetOwningPlayer<AFarmPlayerController>());
}

void UFarmVRPanel::ShowControls(int32 Step)
{
    using namespace FarmVRDisplay;
    if (!Readout) return;
    constexpr int32 Count = UE_ARRAY_COUNT(FarmTouchGuide::Pages);
    ControlsPage = Step ? (ControlsPage+Step+Count)%Count : 0;
    const auto& Page = FarmTouchGuide::Pages[ControlsPage];
    auto Layout = SNew(SVerticalBox);
    auto Heading = SNew(SHorizontalBox);
    Heading->AddSlot().AutoWidth().VAlign(VAlign_Center)[Greyline::Mark("Harvest",29,Amber)];
    Heading->AddSlot().FillWidth(1).Padding(10,0).VAlign(VAlign_Center)
        [Label(16,Amber,TEXT("ASH FARM    /    TOUCH CONTROLS"))];
    Heading->AddSlot().AutoWidth().VAlign(VAlign_Center)
        [Label(17,Cream,*FString::Printf(TEXT("%02d  /  %02d"),ControlsPage+1,Count))];
    Layout->AddSlot().AutoHeight()[Heading];
    auto Progress = SNew(SHorizontalBox);
    for (int32 I=0; I<Count; ++I)
        Progress->AddSlot().FillWidth(1).Padding(0,0,4,0)
            [SNew(SBox).HeightOverride(4)[Plate(I==ControlsPage?Amber:Recess,0,SNullWidget::NullWidget)]];
    Layout->AddSlot().AutoHeight().Padding(0,9,0,5)[Progress];
    Layout->AddSlot().AutoHeight().Padding(0,0,0,6)
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(25,Cream,Page.Title)]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Greyline::Mark("Horizon",36,Blue)]
    ];
    auto Line = [](int32 Size,FLinearColor Tint,const TCHAR* Text)
    {
        return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            .HAlign(HAlign_Left).VAlign(VAlign_Center)[Label(Size,Tint,Text)];
    };
    for (const auto& Row : Page.Rows)
    {
        auto Entry = SNew(SHorizontalBox);
        Entry->AddSlot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(175)[Line(17,Blue,Row.Input)]];
        Entry->AddSlot().FillWidth(1).VAlign(VAlign_Center)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Line(17,Cream,Row.Action)]
            + SVerticalBox::Slot().AutoHeight().Padding(0,3,0,0)[Line(15,Mist,Row.Detail)]
        ];
        Layout->AddSlot().FillHeight(1).Padding(0,2)[Plate(Recess,FMargin(13,0),Entry)];
    }
    Layout->AddSlot().AutoHeight().Padding(0,9,0,12)[Line(15,Amber,Page.Tip)];
    auto Nav = SNew(SHorizontalBox);
    static const FButtonStyle Primary = FButtonStyle(ButtonStyle())
        .SetNormal(FSlateColorBrush(Amber)).SetHovered(FSlateColorBrush(Cream)).SetPressed(FSlateColorBrush(Blue));
    auto Key = [&](FName Id,const TCHAR* Name,bool Highlight=false)
    {
        Nav->AddSlot().FillWidth(Id=="GuideClose"?1.55f:1.f).Padding(4,0)
        [
            SNew(SButton).Tag(Id).ButtonStyle(Highlight?&Primary:&ButtonStyle()).IsFocusable(false)
            .ClickMethod(EButtonClickMethod::MouseDown)
            .OnClicked_UObject(this,&UFarmVRPanel::ControlsAction,Id)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)[Label(17,Highlight?Ink:Cream,Name)]
        ];
    };
    Key("GuideBack",ControlsPage?TEXT("B    Back"):TEXT("B    Last"));
    Key("GuideClose",TEXT("Close    /    Right grip"),ControlsPage==Count-1);
    Key("GuideNext",ControlsPage==Count-1?TEXT("A    First"):TEXT("A    Next"),ControlsPage<Count-1);
    Layout->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(57)[Nav]];
    Readout->Root->SetContent(Plate(Ink,FMargin(22,17),Layout));
}

FReply UFarmVRPanel::ControlsAction(FName Action)
{
    if (!ShowingControls()) return FReply::Handled();
    if (Action=="GuideClose") bCloseControls=true;
    else ShowControls(Action=="GuideNext"?1:-1);
    return FReply::Handled();
}

void UFarmVRPanel::ClearContext()
{
    ControlsPage=INDEX_NONE;
    bCloseControls=false;
    bConstruction=false;
    Placement=NAME_None;
    bLabSeeds = false;
    Feedback.Reset();
    StockPage = 0;
    if (!Readout) return;
    Readout->Source = {};
    Readout->Root->SetContent(Readout->Station.ToSharedRef());
    Readout->Pack.Reset();
    Readout->ProvisionPage = INDEX_NONE;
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
        [Label(17,Mist,TEXT("Right trigger   Select          Right grip   Backpack / Close"))];

    UI.Root = SNew(SBox);
    UI.Station = Plate(Ink,22,Layout);
    UI.Root->SetContent(UI.Station.ToSharedRef());
    RefreshPanel(GetOwningPlayer<AFarmPlayerController>());
    return UI.Root.ToSharedRef();
}

void UFarmVRPanel::RefreshPanel(AFarmPlayerController* PC)
{
    using namespace FarmVRDisplay;
    if (ShowingControls()) return;
    if (!Readout || !IsValid(PC) || PC!=GetOwningPlayer() || !PC->GetGameInstance()) return;
    auto* Stock = PC->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    if (!Stock) return;
    AActor* Target = PC->GetSelectedFarmActor();
    auto& UI = *Readout;
    if (Subject.Get()!=Target || Subject.IsStale())
    {
        Subject = Target;
        UI.ProvisionPage = INDEX_NONE;
        StockPage = 0;
        bLabSeeds = false;
        Feedback.Reset();
        UI.BoundKeys.Reset();
        UI.Actions->ClearChildren();
    }
    const auto* Kit = PC->GetExpeditionLoadout();
    const auto* Season = PC->GetWorld()->GetGameState<AFarmSeason>();
    if (!Target && UI.Source.Kind==Farmstead::EStation::None && !bConstruction &&
        (!Season || Season->Result.IsNone()))
    {
        if (!UI.Pack)
        {
            UI.Pack=FieldPack::Build(PC,true);
            UI.Root->SetContent(UI.Pack.ToSharedRef());
        }
        return;
    }
    if (UI.Pack)
    {
        UI.Root->SetContent(UI.Station.ToSharedRef());
        UI.Pack.Reset();
    }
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
    else if (bConstruction)
    {
        auto* Buildings=PC->GetWorld()->GetSubsystem<UFarmBuildingSubsystem>();
        Heading=TEXT("Build facilities");
        UI.Capacity->SetText(FText::FromString(FString::Printf(TEXT("Materials   %d"),Stock->GetQuantity("Materials"))));
        Values[0]=FString::Printf(TEXT("Auto MG   /   %d"),AWatchGun::Cost(false));
        Values[1]=FString::Printf(TEXT("Laser turret   /   %d"),AWatchGun::Cost(true));
        Values[2]=FString::Printf(TEXT("Shelter   /   %d"),Buildings?Buildings->GetBuildCost("Shelter"):0);
        Values[3]=TEXT("Greenhouse   /   3 at bed");
        Values[4]=TEXT("Depot extension");
        Values[5]=Stock->GetInstalledBays()<Stock->MaxBays ? FString::Printf(TEXT("%d materials"),Stock->NextBayCost()) : TEXT("Full size");
        Hint=TEXT("Choose a site with the trigger. Right grip cancels.");
        Key("WatchMG",TEXT("Auto MG"));
        Key("WatchBeam",TEXT("Laser turret"));
        Key("Shelter",TEXT("Shelter"));
        if (Stock->GetInstalledBays()<Stock->MaxBays) Key("Extend",TEXT("Extend depot"));
        Key("ToPack",TEXT("Back"));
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
        const auto* Plant = Bed->CurrentPlant.Get();
        const bool Covered = Bed->FindComponentByClass<UGreenhouseCoverComponent>()!=nullptr;
        Values[0]=Plant?Stock->ResourceLabel(Plant->GetConfig().HarvestItemId):FString(TEXT("No crop planted"));
        Values[1]=Plant?FString::Printf(TEXT("Growth   %.0f%%"),FMath::FloorToFloat(100.f*Plant->GetProgress())):FString();
        Values[2]=FString::Printf(TEXT("Watered   %d / 2"),Bed->GetWaterings());
        Values[3]=FString::Printf(TEXT("Bottles in pack   %d"),Kit?Kit->GetCarryQuantity("Water"):0);
        Values[4]=Covered ? TEXT("Greenhouse   +25%") : TEXT("Open field");
        Values[5]=FString::Printf(TEXT("Materials   %d"),Stock->GetQuantity("Materials"));
        if (Plant) bLabSeeds=false;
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
        else
        {
            if (!Plant)
            {
                Hint=TEXT("Plant, then water once at 0% and once at 50%.");
                Key("Carrot",TEXT("Plant carrot"));
                Key("Cabbage",TEXT("Plant cabbage"));
                Key("LabSeeds",TEXT("Lab seeds"));
            }
            else if (Plant->IsMature())
            {
                Hint=TEXT("Ready to harvest. A eats one, B packs the rest.");
                Key("Harvest",TEXT("Harvest"));
            }
            else if (Bed->NeedsWater())
            {
                Hint=TEXT("Growth paused. Use one bottle from your backpack.");
                Key("Irrigate",TEXT("Water / 1 bottle"));
            }
            else Hint=Bed->GetWaterings()==1 ? TEXT("Growing. Water again at 50%.") : TEXT("Growing. No more watering needed.");
            if (!Covered && Bed->IsOperational()) Key("Cover",TEXT("Cover / 3 mats"));
            if (Bed->GetDurability()<100) Key("Repair",TEXT("Repair / 1 mat"));
        }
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
        Values[3] = FString::Printf(TEXT("Materials   %d"),Stock->GetQuantity("Materials"));
        Values[4] = TEXT("Bottled water");
        Values[5] = FString::Printf(TEXT("%d in pack"),Kit?Kit->GetCarryQuantity("Water"):0);
        Hint = TEXT("The pump holds utility water. Crops need sealed bottles.");
        if (Well->GetDurability()>0) Key("Pump",TEXT("Pump water"));
        if (Well->GetDurability()<100) Key("Repair",TEXT("Repair / 1 material"));
    }
    else if (auto* Gate = Cast<AFarmGate>(Target))
    {
        Heading = Gate->IsNorthGate() ? TEXT("North gate") : TEXT("South gate");
        Values[0] = FString::Printf(TEXT("Opening   %.0f%%"),100.f*Gate->GetOpenFraction());
        Values[1] = FString::Printf(TEXT("Integrity   %.0f%%"),Gate->GetIntegrity());
        Values[2] = Gate->IsObstructed() ? TEXT("Lane blocked") : Gate->CanPass() ? TEXT("Passable") : TEXT("Wait for clearance");
        Values[3] = FString::Printf(TEXT("Materials   %d"),Stock->GetQuantity("Materials"));
        Values[4] = TEXT("Night lockdown");
        Values[5] = TEXT("20:00 to 06:00");
        Hint = Gate->GetPrompt();
        if (Gate->GetIntegrity()>0) Key("Gate",TEXT("Operate gate"));
        if (Gate->GetIntegrity()<100) Key("GateRepair",TEXT("Repair / 2 materials"));
    }
    else if (Target && Target->IsA<ATradeStation>())
    {
        Heading=TEXT("Seed reserve");
        Hint=TEXT("Replace a starter seed when the depot runs out.");
        Values[0]=FString::Printf(TEXT("Carrot   %d"),Stock->GetQuantity("Seed_Carrot"));
        Values[1]=FString::Printf(TEXT("Cabbage   %d"),Stock->GetQuantity("Seed_Cabbage"));
        Key("Seed_Carrot",TEXT("Carrot seed +1"));
        Key("Seed_Cabbage",TEXT("Cabbage seed +1"));
    }
    else if (UI.ProvisionPage!=INDEX_NONE && Kit)
    {
        Heading = UI.ProvisionPage ? TEXT("Pack produce") : TEXT("Pack rations");
        Hint = TEXT("Select an item to take one from the depot.");
        for (int32 I=0; I<FCitySupplyInfo::Rations; ++I)
        {
            const auto& Item = FCitySupplyInfo::Food(I+UI.ProvisionPage*FCitySupplyInfo::Rations);
            Values[I]=FString::Printf(TEXT("%s   x%d    +%d"),Item.Label,Stock->GetQuantity(Item.Id),Item.Restore);
            Key(Item.Id,Item.Label);
        }
        Key("Inventory",TEXT("Back"));
    }
    else
    {
        auto Entries = Stock->GetEntries();
        const int32 Pages = FMath::Max(1,FMath::DivideAndRoundUp(Entries.Num(),PageSize));
        StockPage %= Pages;
        Heading = TEXT("Seed depot");
        if (Pages>1) Heading += FString::Printf(TEXT("   %d / %d"),StockPage+1,Pages);
        if (Entries.IsEmpty()) Values[0] = TEXT("Depot empty");
        for (int32 I=0; I<PageSize && Entries.IsValidIndex(I+PageSize*StockPage); ++I)
        {
            const auto& Item = Entries[I+PageSize*StockPage];
            Values[I] = FString::Printf(TEXT("%s   %d"),*Stock->ResourceLabel(Item.ResourceId),Item.Quantity);
        }
        Hint = TEXT("Store pack here. Materials and equipment stay with you.");
        Key("Deposit",TEXT("Store pack"));
        if (Pages>1) Key("Next",TEXT("Next page"));
        Key("Provisions",TEXT("Pack rations"));
        Key("Produce",TEXT("Pack produce"));
        Key("Seed_Carrot",TEXT("Carrot seed +1"));
        Key("Seed_Cabbage",TEXT("Cabbage seed +1"));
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
    if (bConstruction)
    {
        if (Action=="ToPack") bConstruction=false;
        else if (Action=="Extend")
        {
            auto* Stock=PC->GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
            const bool Extended=Stock && Stock->FitBay();
            if (Extended) ItemFoley::Use(PC,"Materials");
            Feedback=Extended?TEXT("Depot extended."):TEXT("Check your building materials.");
        }
        else Placement=Action;
    }
    else if ((Action=="Seed_Carrot" || Action=="Seed_Cabbage") &&
             (Cast<ATradeStation>(Target) || Cast<AAshFarmWarehouse>(Target)))
        Feedback=ATradeStation::RequestStarterSeed(PC->GetWorld(),Action)
            ? TEXT("One seed delivered.") : TEXT("Use remaining seeds first and keep one depot slot free.");
    else if (VisitingClinic())
        Readout->Reply = Farmstead::ClinicAction(PC->GetPawn(), Action);
    else if (Readout->Source.Kind != Farmstead::EStation::None)
    {
        // Only a bound destination can reach this branch. The rig fades first
        // and Travel rechecks both ends before moving the physical capsule.
        if (!TravelRequested() && StillInRange(PC->GetPawn()))
            Readout->Destination = FCString::Atoi(*Action.ToString().RightChop(4));
    }
    else if (Action=="Next") ++StockPage;
    else if (Action=="Provisions" || Action=="Produce" || Action=="Inventory")
        Readout->ProvisionPage = Action=="Inventory" ? INDEX_NONE : Action=="Produce" ? 1 : 0;
    else if (Readout->ProvisionPage!=INDEX_NONE && Kit)
    {
        if (auto* Depot = Cast<AAshFarmWarehouse>(Target))
            Feedback = Kit->PackProvision(Depot->GetInventory(),Action) ? TEXT("Added to pack.") : TEXT("Check depot stock and pack space.");
    }
    else if (Action=="Repair")
    {
        if (auto* Hazards = PC->GetWorld()->GetSubsystem<UFarmDisasterSubsystem>())
        {
            if (Hazards->Repair(Target)) ItemFoley::Use(PC,"Materials");
            Feedback = Hazards->GetLastMessage();
        }
    }
    else if (auto* Lab = Cast<ASeedLab>(Target))
        Feedback = Lab->Act(PC,Action);
    else if (auto* Bed = Cast<APlantBed>(Target); Bed)
    {
        if (Action=="LabSeeds" || Action=="FieldCare")
            bLabSeeds = Action=="LabSeeds" && !Bed->CurrentPlant;
        else if (Action=="Carrot" || Action=="Cabbage" || ASeedLab::Unlocked(PC->GetWorld(),Action))
            Feedback = ItemFoley::Sow(Bed,Action) ? TEXT("Seeds planted") : TEXT("Check seed stock and bed.");
        else if (Action=="Harvest")
            Feedback = Bed->HarvestToHand() ? TEXT("In hand. Close, then A to eat or B to pack.") : TEXT("Check ripeness and free your hand.");
        else if (Action=="Cover")
            Feedback = PC->UpgradeSelectedBed() ? TEXT("Greenhouse installed") : TEXT("Requires 3 materials and an open bed.");
        else if (Action=="Irrigate")
        {
            Feedback=ItemFoley::Irrigate(Bed)?TEXT("Watered. One bottle used."):TEXT("Check your backpack for bottled water.");
        }
    }
    else if (auto* Well = Cast<AHandPump>(Target); Well && Action=="Pump")
    {
        const float Added = ItemFoley::Pump(Well);
        Feedback = Added>0 ? FString::Printf(TEXT("Water reserve   +%.0f"),Added) : TEXT("Pump full or offline.");
    }
    else if (auto* Gate = Cast<AFarmGate>(Target))
    {
        if (Action=="Gate" && Gate->GetIntegrity()>0) PC->InteractWithSelected();
        if (Action=="GateRepair")
            Feedback = Gate->Restore() ? TEXT("Gate restored") : TEXT("Repair requires 2 materials.");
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
