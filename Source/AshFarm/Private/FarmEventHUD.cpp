#include "FarmEventHUD.h"
#include "CitySupplies.h"
#include "GreylineRover.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "ExpeditionLoadout.h"
#include "CityInfected.h"
#include "CitySiege.h"
#include "TowerSerpent.h"
#include "NightWatch.h"
#include "GameFramework/Pawn.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FarmEventSubsystem.h"
#include "HandPump.h"
#include "PlantBase.h"
#include "PlantBed.h"
#include "TimerManager.h"
#include "GreylineFieldPlate.h"

void AFarmEventHUD::BeginPlay()
{
    Super::BeginPlay();
    OpenHints();
}

void AFarmEventHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    CloseHints();
    Super::EndPlay(Reason);
}

void AFarmEventHUD::OpenHints()
{
    UWorld* World = GetWorld();
    if (bHintsOpen || !World || !World->IsGameWorld() || IsActorBeingDestroyed()) return;
    UFarmEventSubsystem* Bus = World->GetSubsystem<UFarmEventSubsystem>();
    if (!Bus) return;
    MatureChannel = Bus->GetChannel(FarmEvents::CropMatured());
    WaterChannel = Bus->GetChannel(FarmEvents::PumpWaterChanged());
    if (!MatureChannel.IsValid() || !WaterChannel.IsValid()) return;
    MatureChannel->OnEvent.AddUniqueDynamic(this, &AFarmEventHUD::OnMature);
    WaterChannel->OnEvent.AddUniqueDynamic(this, &AFarmEventHUD::OnWaterChanged);
    bHintsOpen = true;
    ReadSnapshot();
    // A HUD can start before the placed wells have applied their configured initial water.
    if (!World->HasBegunPlay())
    {
        InitialSnapshotTimer = GetWorldTimerManager().SetTimerForNextTick(this, &AFarmEventHUD::ReadSnapshot);
    }
}

void AFarmEventHUD::CloseHints()
{
    if (MatureChannel.IsValid()) MatureChannel->OnEvent.RemoveDynamic(this, &AFarmEventHUD::OnMature);
    if (WaterChannel.IsValid()) WaterChannel->OnEvent.RemoveDynamic(this, &AFarmEventHUD::OnWaterChanged);
    MatureChannel.Reset();
    WaterChannel.Reset();
    for (const auto& Entry : WaterByPump)
    {
        if (AHandPump* Pump = Entry.Key.Get())
        {
            Pump->OnDestroyed.RemoveDynamic(this, &AFarmEventHUD::OnPumpDestroyed);
        }
    }
    WaterByPump.Reset();
    if (GetWorld())
    {
        GetWorldTimerManager().ClearTimer(InitialSnapshotTimer);
        GetWorldTimerManager().ClearTimer(MaturityTimer);
    }
    bHintsOpen = false;
    WaterText.Reset();
    MaturityText.Reset();
}

void AFarmEventHUD::ReadSnapshot()
{
    if (!bHintsOpen) return;
    for (TActorIterator<AHandPump> It(GetWorld()); It; ++It)
    {
        TrackPump(*It, It->GetCurrentWater());
    }
    FormatWaterText();
    TArray<FString> Beds;
    for (TActorIterator<APlantBed> It(GetWorld()); It; ++It)
    {
        if (IsValid(It->CurrentPlant) && It->CurrentPlant->IsMature())
        {
            Beds.Add(FString::Printf(TEXT("%d (%s)"), It->BedID, *It->CurrentPlant->GetYield().CropRow.ToString()));
        }
    }
    if (!Beds.IsEmpty())
    {
        Beds.Sort();
        ShowMaturityText(FString::Printf(TEXT("Ready to harvest  %s"), *FString::Join(Beds, TEXT(", "))));
    }
}

void AFarmEventHUD::TrackPump(AHandPump* Pump, double Water)
{
    Pump->OnDestroyed.AddUniqueDynamic(this, &AFarmEventHUD::OnPumpDestroyed);
    WaterByPump.Add(Pump, Water);
}

void AFarmEventHUD::FormatWaterText()
{
    double Reserve=0;
    for (const auto& Entry : WaterByPump)
        if (Entry.Key.IsValid()) Reserve+=Entry.Value;
    WaterText=WaterByPump.IsEmpty()?FString():FString::Printf(TEXT("Well reserve     %s"),
        *FString::SanitizeFloat(Reserve,0));
}

void AFarmEventHUD::OnPumpDestroyed(AActor* Actor)
{
    WaterByPump.Remove(CastChecked<AHandPump>(Actor));
    FormatWaterText();
}

void AFarmEventHUD::OnWaterChanged(const FFarmEvent& Event)
{
    AHandPump* Pump = Cast<AHandPump>(Event.Source);
    if (!bHintsOpen || !IsValid(Pump) || Pump->IsActorBeingDestroyed()) return;
    ++EventCount;
    TrackPump(Pump, Event.Value);
    FormatWaterText();
}

void AFarmEventHUD::OnMature(const FFarmEvent& Event)
{
    if (!bHintsOpen) return;
    ++EventCount;
    ShowMaturityText(FString::Printf(TEXT("Bed %d ready to harvest  %s"), Event.BedId, *Event.ItemId.ToString()));
}

void AFarmEventHUD::ShowMaturityText(FString Text)
{
    MaturityText = MoveTemp(Text);
    GetWorldTimerManager().SetTimer(MaturityTimer, this, &AFarmEventHUD::ClearMaturityText, 5.0f, false);
}

void AFarmEventHUD::ClearMaturityText()
{
    MaturityText.Reset();
}

namespace
{
    constexpr float VitalWidth=468.f;

    // The left instrument is shared by the walking HUD, the kit and the
    // management views. Keep the 0..100 track visible when fatigue limits it.
    void DrawVitals(const GreylineField::FPlate& Strip,const UExpeditionLoadoutComponent& Kit,
                    bool ShowMedkit,bool InKit=false)
    {
        using namespace GreylineField;
        const float HP=Kit.GetHealth(), Energy=Kit.GetStamina(), Cap=Kit.GetMaxStamina();
        const float Food=Kit.GetHunger(), Water=Kit.GetThirst();
        const bool Hungry=Food<=Kit.LowNeed, Thirsty=Water<=Kit.LowNeed;
        const bool Critical=FMath::Min(Food,Water)<=Kit.CriticalNeed;
        const auto Pulse=HP<=30?Danger:Aqua;
        const auto Power=Kit.IsExhausted()?Danger:Leaf;
        Strip.Block(0,0,VitalWidth,49,Ink);
        for (float U : {120.f,255.f,359.f}) Strip.Block(U,9,1,30,Track);

        Strip.Block(10,17,14,4,Pulse);
        Strip.Block(15,12,4,14,Pulse);
        if (ShowMedkit)
        {
            Strip.Label(FString::FromInt(FMath::CeilToInt(HP)),32,18,1.35f,Paper,0,39);
            Strip.Key(TEXT("H"),76,10,Kit.GetMedkits()?Aqua:Muted);
            Strip.Label(FString::FromInt(Kit.GetMedkits()),110,18,1.f,Paper,1,15);
        }
        else
        {
            Strip.Label(TEXT("HEALTH"),30,18,.89f,Paper,0,47);
            Strip.Label(FString::FromInt(FMath::CeilToInt(HP)),110,18,1.15f,Paper,1,30);
        }
        Strip.Gauge(10,35,100,10,HP*.01f,Pulse);

        Strip.Stroke(139,10,132,19,2.5f,Power);
        Strip.Stroke(131,19,141,18,2.5f,Power);
        Strip.Stroke(140,18,133,27,2.5f,Power);
        Strip.Label(TEXT("STAMINA"),148,18,.89f,Paper,0,50);
        const auto Charge=Cap<100.f?FString::Printf(TEXT("%d/%d"),FMath::CeilToInt(Energy),FMath::CeilToInt(Cap))
            :FString::FromInt(FMath::CeilToInt(Energy));
        Strip.Label(Charge,245,18,1.15f,Cap<100.f?Amber:Paper,1,44);
        Strip.Gauge(130,35,115,10,Energy*.01f,Power);
        if (Cap<100.f) Strip.Block(130+Cap*1.15f,33,2,8,Amber);

        auto Need=[&](float U,float Width,float Value,bool Drink)
        {
            const auto Tint=Value<=Kit.CriticalNeed?Danger:Value<=Kit.LowNeed?Amber:Drink?Aqua:Paper;
            if (Drink) Strip.Drop(U,10,Tint);
            else Strip.Wheat(U,10,Tint);
            Strip.Label(Drink?TEXT("WATER"):TEXT("FOOD"),U+19,18,.89f,Paper,0,Width-51);
            Strip.Label(FString::FromInt(FMath::CeilToInt(Value)),U+Width,18,1.15f,Value<=Kit.LowNeed?Tint:Paper,1,29);
            Strip.Gauge(U,35,Width,10,Value*.01f,Tint);
        };
        Need(265,84,Food,false);
        Need(369,89,Water,true);

        if (Hungry || Thirsty || Kit.IsExhausted())
        {
            const auto Tint=Critical?Danger:Amber;
            const TCHAR* Condition=Hungry && Thirsty?TEXT("Hungry and thirsty"):Hungry?TEXT("Hungry"):TEXT("Thirsty");
            const FString Warning=Hungry || Thirsty ? FString::Printf(TEXT("%s   /   %s"),Condition,
                Critical?TEXT("Losing HP"):TEXT("Lower stamina")) : FString(TEXT("Exhausted   /   Rest to sprint"));
            // The kit has space directly above its header. In the world, stay
            // below the pickup notification and clear of the crosshair.
            const float Top=InKit?-66.f:-27.f;
            Strip.Block(255,Top,213,24,Ink);
            Strip.Block(255,Top,3,24,Tint);
            Strip.Label(Warning,265,Top+12,.96f,Tint,0,193);
        }
    }

    // Project the selection on the ground plane. Retain the view through the
    // middle of a crop or machine. A shelter preview also marks its height.
    void DrawFarmFootprint(AFarmEventHUD& HUD,const AFarmPlayerController& PC,float Scale)
    {
        FVector Center,Size;
        bool bAvailable=false;
        const bool Preview=PC.ShelterFootprint(Center,Size,bAvailable);
        if (!Preview)
        {
            if (PC.IsFirstPerson() || !PC.PlacementHint().IsEmpty()) return;
            auto* Focus=PC.GetSelectedFarmActor();
            if (!IsValid(Focus)) return;
            Focus->GetActorBounds(false,Center,Size);
            Center.Z=FMath::Max(0.,Center.Z-Size.Z);
            Size+=FVector(9,9,0);
        }
        Center.Z+=5.;
        const FLinearColor Color=Preview?(bAvailable?GreylineField::Aqua:GreylineField::Danger):GreylineField::Amber;
        FVector2D Corners[4];
        for (int32 I=0;I<4;++I)
        {
            const FVector Position=Center+FVector((I==0 || I==3)?-Size.X:Size.X,I<2?-Size.Y:Size.Y,0);
            if (!PC.ProjectWorldLocationToScreen(Position,Corners[I],true)) return;
        }
        auto Stroke=[&](FVector2D A,FVector2D B,float Weight,FLinearColor Tint)
        {
            HUD.DrawLine(A.X,A.Y,B.X,B.Y,Tint,FMath::Max(1.f,Weight*Scale));
        };
        for (int32 I=0;I<4;++I)
        {
            const auto A=Corners[I], B=Corners[(I+1)%4];
            const auto Leg=(B-A).GetClampedToMaxSize(28.f*Scale);
            if (Preview)
            {
                Stroke(A,B,1.5f,Color.CopyWithNewOpacity(.71f));
                const FVector Top=Center+FVector((I==0 || I==3)?-Size.X:Size.X,I<2?-Size.Y:Size.Y,2.*Size.Z);
                FVector2D Upper;
                if (PC.ProjectWorldLocationToScreen(Top,Upper,true))
                    Stroke(A,Upper,1.3f,Color.CopyWithNewOpacity(.6f));
            }
            Stroke(A,A+Leg,6,GreylineField::Ink); Stroke(B,B-Leg,6,GreylineField::Ink);
            Stroke(A,A+Leg,3,Color); Stroke(B,B-Leg,3,Color);
        }
    }
}

void AFarmEventHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* PC=Cast<AFarmPlayerController>(GetOwningPlayerController());
    if (!Canvas || !PC || PC->IsFarmVR() || (PC->Terminal && (PC->Terminal->Modal() ||
        (!PC->IsKitOpen() && PC->Terminal->GetVisibility()==ESlateVisibility::Collapsed)))) return;
    const float W=Canvas->ClipX,H=Canvas->ClipY,X=W*.5f,Y=H*.5f;
    if (PC->IsDriving()) PC->GetRover()->DrawGuns(this,X,Y);
    auto* Watch=ANightWatch::Find(GetWorld());
    auto* Siege=ACitySiegeDirector::Find(GetWorld());
    const float BannerScale=FMath::Clamp(W/1440.f,.67f,1.3f);
    auto Banner=[&](const FString& Text,float Top,FLinearColor Color)
    {
        if (Text.IsEmpty()) return;
        auto* Typeface=GEngine->GetLargeFont();
        float Width,Height;
        GetTextSize(Text,Width,Height,Typeface,BannerScale);
        const float Left=X-Width*.5f;
        DrawRect(FLinearColor(.017f,.023f,.023f,.91f),Left-14,Top-5,Width+28,Height+10);
        DrawRect(Color,Left-14,Top-5,3,Height+10);
        DrawText(Text,Color,Left,Top,Typeface,BannerScale);
    };
    if (!PC->IsDriving() && !PC->IsKitOpen() && !PC->IsJetpackActive())
        DrawFarmFootprint(*this,*PC,BannerScale);
    if (Watch) Banner(Watch->Status(),H*.169f,FLinearColor(1.f,.62f,.23f));
    const auto* Viper=PC->TowerSerpent.Get();
    const FString Venom=IsValid(Viper)?Viper->GetWarning():FString();
    if (!Venom.IsEmpty()) Banner(Venom,H*.087f,FLinearColor(.69f,.96f,.25f));
    else if (Siege) Banner(Siege->GetWarning(),H*.087f,GreylineField::Amber);
    Banner(PC->PlacementHint(),H*.73f,FLinearColor(.60f,.91f,.93f));
    using GreylineField::FPlate;
    const auto* Kit=PC->GetExpeditionLoadout();
    const bool InTransit=PC->IsDriving() || PC->IsJetpackActive();
    if (InTransit)
    {
        if (const auto* City=ACityInfectedDirector::Find(GetWorld()))
            Banner(City->GetWarning(),H*.25f,GreylineField::Amber);
        if (PC->IsDriving())
        {
            const float Hull=PC->GetRover()->GetHullPercent();
            const FString Status=Hull<=0.f ? TEXT("HULL  0%    /    Power limited    /    Break contact to repair") :
                FString::Printf(TEXT("HULL  %d%%"),FMath::CeilToInt(Hull));
            Banner(Status,H*.71f,Hull<=30.f ? GreylineField::Danger : GreylineField::Aqua);
        }
    }
    const float S=FMath::Clamp(FMath::Min(W/1100.f,H/625.f),.75f,1.65f);
    const float DPI=UWidgetLayoutLibrary::GetViewportScale(this);
    if (Kit && !Kit->IsDowned() && !PC->IsKitOpen())
    {
        // Leave the bottom centre for the management toolbar, vehicle speed,
        // boarding and lift prompts. Slate offsets use the viewport DPI curve.
        const bool OnFoot=PC->Exploring() && !InTransit;
        const float Scale=FMath::Min3(S,W/1200.f,DPI*(OnFoot?1.78f:1.38f));
        const float Bottom=OnFoot?H-21*S:H-105*DPI;
        DrawVitals({*this,OnFoot?22*S:24*DPI,Bottom-49*Scale,Scale},*Kit,OnFoot);
    }
    if (!PC->Exploring())
    {
        if (bHintsOpen)
        {
            // Keep well reserves separate from the sealed cans in the depot.
            // Lower corners stay clear of the central placement prompt.
            const FPlate Strip{*this,24*DPI,H-90*DPI,DPI};
            if (!WaterText.IsEmpty())
            {
                Strip.Block(0,0,184,39,GreylineField::Ink);
                Strip.Block(0,0,4,39,GreylineField::Aqua);
                Strip.Label(WaterText,16,19.5f,1.19f,GreylineField::Paper,0,155);
            }
            if (!MaturityText.IsEmpty()) Banner(MaturityText,H*.65f,GreylineField::Aqua);
        }
        if (!PC->IsIncapacitated()) return;
    }
    if (!Kit || InTransit) return;
    const auto Ink=GreylineField::Ink, Cream=GreylineField::Paper, Mint=GreylineField::Aqua,
        Gold=GreylineField::Amber, Red=GreylineField::Danger, Quiet=GreylineField::Muted;
    auto* Font=GEngine->GetLargeFont();
    auto TextAt=[&](const FString& Str, float Left, float Top, FLinearColor Tint, float Size, bool Center=false)
    {
        Size*=1.24f;
        float Width,Height;
        GetTextSize(Str,Width,Height,Font,Size);
        DrawText(Str,Tint,Left-(Center?Width*.5f:0.f),Top-Height*.5f,Font,Size);
    };
    if (Kit->IsDowned())
    {
        DrawRect(FLinearColor(.04f,0.f,.002f,.65f),0,0,W,H);
        TextAt(TEXT("SIGNAL LOST"),X,Y-24*S,Red,1.25f*S,true);
        TextAt(FString::Printf(TEXT("Returning to base in %.1f s"),Kit->GetDownedRemaining()),X,Y+15*S,Cream,.81f*S,true);
        return;
    }
    if (Kit->GetDamageFlash()>0.f)
    {
        for (int32 I=0;I<12;++I)
        {
            const FLinearColor Hurt(.85f,.016f,0,.42f*Kit->GetDamageFlash()*(1.f-I/12.f));
            DrawRect(Hurt,0,I*3*S,W,3*S);
            DrawRect(Hurt,0,H-(I+1)*3*S,W,3*S);
        }
    }
    if (PC->IsKitOpen())
    {
        DrawRect(FLinearColor(.003f,.009f,.009f,.38f),0,0,W,H);
        const TCHAR* Labels[]={TEXT("Field knife"),TEXT("Carbine"),TEXT("Rocket launcher"),
            TEXT("Laser cannon"),TEXT("Reload"),TEXT("Use medkit")};
        const TCHAR* Keys[]={TEXT("1"),TEXT("2"),TEXT("3"),TEXT("4"),TEXT("R"),TEXT("H")};
        const int32 Hover=PC->HoveredKitSlot();
        float Unit;
        PC->KitTile(0,W,H,Unit);
        const FPlate Sheet{*this,X,Y,Unit};
        Sheet.Block(-279,-179,558,380,Ink);
        Sheet.Key(TEXT("04"),-269,-166,Gold,27);
        Sheet.Label(TEXT("FIELD KIT"),-232,-158,1.28f,Cream);
        Sheet.Label(TEXT("LMB   Select      RMB   Close"),268,-158,.91f,Quiet,1);
        DrawVitals({*this,X-269*Unit,Y-139*Unit,Unit*538.f/VitalWidth},*Kit,false,true);
        for (int32 I=0;I<6;++I)
        {
            // The full 174 x 70 stamp is the controller's click target.
            const auto Tile=PC->KitTile(I,W,H,Unit);
            const FPlate Slot{*this,float(Tile.X)-87*Unit,float(Tile.Y)-35*Unit,Unit};
            const bool Equipped=I==static_cast<int32>(Kit->GetWeapon());
            const bool Ready=I<4 ? Kit->Owns(static_cast<EFieldWeapon>(I)) :
                I==4 ? Kit->GetReserve()>0 && Kit->GetMagazine()<Kit->GetCapacity() && !Kit->IsReloading() :
                Kit->GetMedkits()>0 && Kit->GetHealth()<100.f && !Kit->IsReloading();
            const bool Focused=I==Hover;
            const auto Tint=Focused?Gold:Equipped?Mint:Ready?Cream:Quiet;
            Slot.Block(0,0,174,70,Focused?GreylineField::Track:GreylineField::Slate);
            if (Focused || Equipped) Slot.Block(0,0,174,2,Tint);
            Slot.Key(Keys[I],9,8,Tint);
            Slot.Label(Labels[I],33,16,1.04f,Ready?Cream:Quiet,0,134);
            FPlate{*this,Slot.X+9*Unit,Slot.Y+36*Unit,.92f*Unit}.Stencil(I,Ready?Cream:Quiet,Ready?Gold:GreylineField::Track);
            FString State;
            if (I==5)
            {
                State=FString::Printf(TEXT("%d   /   +40 HP"),Kit->GetMedkits());
                if (Kit->GetHealth()>=100.f) State=FString::Printf(TEXT("%d   /   Full HP"),Kit->GetMedkits());
                if (!Kit->GetMedkits()) State=TEXT("No kits");
            }
            else if (I==4)
            {
                if (!Kit->GetCapacity()) State=TEXT("No magazine");
                else if (Kit->IsReloading()) State=TEXT("Reloading");
                else if (Kit->GetMagazine()>=Kit->GetCapacity()) State=TEXT("Full");
                else if (!Kit->GetReserve()) State=TEXT("No reserve");
                else State=FString::Printf(TEXT("%d  /  %d"),Kit->GetMagazine(),Kit->GetReserve());
            }
            else State=!Ready?TEXT("Not found"):Equipped?TEXT("Equipped"):TEXT("Equip");
            Slot.Label(State,164,46,.91f,Tint,1,85);
        }
        Sheet.Block(-269,85,538,1,GreylineField::Track);
        Sheet.Label(TEXT("PACK"),-269,105,.92f,Gold);
        const FName Goods[]={TEXT("Wood"),TEXT("Scrap"),TEXT("Maw_Trophy")};
        const TCHAR* Names[]={TEXT("Timber"),TEXT("Scrap"),TEXT("Trophies")};
        for (int32 I=0;I<3;++I)
        {
            const float U=I*154-173.f;
            Sheet.Label(Names[I],U,105,.92f,Quiet);
            Sheet.Label(FString::FromInt(Kit->GetCarryQuantity(Goods[I])),U+134,105,1.02f,Cream,1,40);
        }
        for (int32 I=0;I<FCitySupplyInfo::FoodSlots;++I)
        {
            const auto& Food=FCitySupplyInfo::Get(ECitySupply(I));
            const int32 Count=Kit->GetCarryQuantity(Food.Id);
            const bool Focused=Hover==6+I;
            const bool Drink=ECitySupply(I)==ECitySupply::Water;
            const bool Usable=Kit->CanConsumeProvision(Food.Id);
            const auto Accent=Drink?Mint:GreylineField::Leaf;
            const auto Tile=PC->KitTile(6+I,W,H,Unit);
            const FPlate Slot{*this,float(Tile.X)-51*Unit,float(Tile.Y)-28*Unit,Unit};
            Slot.Block(0,0,102,56,Focused?GreylineField::Track:GreylineField::Slate);
            Slot.Block(0,0,102,2,Focused?Gold:Usable?Accent:GreylineField::Track);
            const FString Title=Focused && Usable ? FString::Printf(TEXT("%s %s"),Drink?TEXT("Drink"):TEXT("Eat"),Food.Label)
                : FString(Food.Label);
            Slot.Label(Title,7,16,1.f,Count?Cream:Quiet,0,88);
            Slot.Label(FString::Printf(TEXT("x%d"),Count),7,39,.95f,Count?Gold:Quiet,0,30);
            FString Effect=FString::Printf(TEXT("+%d %s"),Food.Restore,Drink?TEXT("Water"):TEXT("Food"));
            if (Focused && !Usable) Effect=!Count?TEXT("Empty"):Kit->IsReloading()?TEXT("Reloading"):TEXT("Full");
            Slot.Label(Effect,95,39,.91f,Usable?Accent:Quiet,1,56);
        }
        return;
    }
    if (!PC->HasFieldControl()) return;
    if (const auto* City=ACityInfectedDirector::Find(GetWorld()); City &&
        (City->GetActiveCount() || (Watch && Watch->GetRaiders()) || (Siege && Siege->GetActiveCount())
         || (IsValid(Viper) && !Viper->IsRepelled() && Viper->GetAction()!="Dormant")))
    {
        const FString Warning=City->GetWarning();
        if (!Warning.IsEmpty())
        {
            DrawRect(Ink,X-190*S,61*S,380*S,31*S);
            DrawRect(Red,X-190*S,61*S,4*S,31*S);
            TextAt(Warning,X,76*S,Gold,.76f*S,true);
        }
        FVector Eye;
        FRotator Aim;
        PC->GetPlayerViewPoint(Eye,Aim);
        FHitResult Contact;
        FCollisionQueryParams Ray(SCENE_QUERY_STAT(InfectedSight),false,PC->GetPawn());
        GetWorld()->LineTraceSingleByChannel(Contact,Eye,Eye+Aim.Vector()*11000.,ECC_Visibility,Ray);
        if (IsValid(Viper) && Contact.GetActor()==Viper && !Viper->IsRepelled())
        {
            DrawRect(Ink,X-115*S,Y-81*S,230*S,28*S);
            TextAt(FString::Printf(TEXT("SPIRE VIPER    %d m"),FMath::RoundToInt(Contact.Distance/100.f)),
                X,Y-69*S,Cream,.71f*S,true);
            DrawRect(Red,X-115*S,Y-56*S,230*S*Viper->GetHealth()/Viper->GetMaxHealth(),3*S);
        }
        if (const auto* Giant=Cast<ACityTitan>(Contact.GetActor()); Giant && !Giant->IsDead())
        {
            DrawRect(Ink,X-115*S,Y-81*S,230*S,28*S);
            TextAt(FString::Printf(TEXT("%s    %d m"),*Giant->GetVariant().ToString().ToUpper(),FMath::RoundToInt(Contact.Distance/100.f)),
                X,Y-69*S,Cream,.71f*S,true);
            DrawRect(Red,X-115*S,Y-56*S,230*S*Giant->GetHealth()/Giant->GetMaxHealth(),3*S);
        }
        if (const auto* Enemy=Cast<ACityInfected>(Contact.GetActor()); Enemy && !Enemy->IsDead())
        {
            const auto Name=Enemy->GetVariant().ToString().ToUpper();
            DrawRect(Ink,X-75*S,Y-81*S,150*S,28*S);
            TextAt(FString::Printf(TEXT("%s    %d m"),*Name,FMath::RoundToInt(Contact.Distance/100.f)),
                X,Y-69*S,Cream,.71f*S,true);
            DrawRect(Red,X-75*S,Y-56*S,150*S*Enemy->GetHealth()/FMath::Max(1.f,Enemy->GetMaxHealth()),3*S);
        }
    }
    const bool Blade=Kit->GetWeapon()==EFieldWeapon::Knife;
    const bool Beam=Kit->GetWeapon()==EFieldWeapon::Laser;
    const bool Hot=Beam && Kit->IsOverheated();
    const float Bottom=H-21*S;
    const FPlate Belt{*this,W-238*S,Bottom-49*S,S};
    Belt.Block(0,0,216,49,Ink);
    FPlate{*this,Belt.X+9*S,Belt.Y+7*S,.96f*S}.Stencil(int32(Kit->GetWeapon()),Cream,Hot?Red:Gold);
    const FString Readout=Blade ? TEXT("MELEE") : Beam ? FString::Printf(TEXT("%d%%"),FMath::RoundToInt(Kit->GetHeat()*100.f))
        : FString::Printf(TEXT("%02d / %02d"),Kit->GetMagazine(),Kit->GetReserve());
    const TCHAR* ShortName=Blade?TEXT("KNIFE"):Beam?TEXT("LASER"):
        Kit->GetWeapon()==EFieldWeapon::Launcher?TEXT("LAUNCHER"):TEXT("CARBINE");
    Belt.Label(ShortName,81,16,.91f,Cream,0,64);
    Belt.Label(Readout,206,16,1.14f,Hot || (!Blade && !Beam && !Kit->GetMagazine()) ? Red:Gold,1,58);
    Belt.Label(TEXT("MMB   Kit"),10,36,.81f,Quiet,0,65);
    if (Kit->IsReloading() || Beam)
        Belt.Gauge(81,34,125,12,Kit->IsReloading()?Kit->GetReloadProgress():Kit->GetHeat(),Hot?Red:Mint);
    else if (!Blade)
        Belt.Gauge(81,34,125,Kit->GetCapacity(),float(Kit->GetMagazine())/FMath::Max(1,Kit->GetCapacity()),Gold);
    else Belt.Label(TEXT("Wheel   Swap"),206,36,.83f,Quiet,1);

    const auto Hint=PC->InteractionHint();
    const bool Hit=Kit->GetHitFlash()>0.f;
    const auto Cross=Hit?Gold:Hint.IsNone()?Cream:Mint;
    const FPlate Sight{*this,X,Y,S};
    Sight.Block(-2,-2,4,4,Ink);
    Sight.Block(-1.2f,-1.2f,2.4f,2.4f,Cross);
    const float Gap=(6.f+Kit->GetHitFlash()*6.f)*(1.f-PC->AimFraction());
    for (int32 A : {-1,1})
    {
        if (Gap>1)
        {
            for (int32 Pass=0;Pass<2;++Pass)
            {
                const auto Color=Pass?Cross:Ink;
                const float Stroke=Pass?1.6f:3.f;
                Sight.Stroke(A*Gap,0,A*(Gap+5),0,Stroke,Color);
                if (!Blade) Sight.Stroke(0,A*Gap,0,A*(Gap+4),Stroke,Color);
                if (Beam || Kit->GetWeapon()==EFieldWeapon::Launcher)
                    Sight.Stroke(A*(Gap+5),-3,A*(Gap+5),3,Stroke,Color);
            }
        }
        if (Hit)
            for (int32 B : {-1,1}) Sight.Stroke(A*6,B*6,A*12,B*12,2,Gold);
    }
    FString Tip;
    if (!Hint.IsNone())
    {
        const TCHAR* Action=Hint=="Armory"?TEXT("Collect armory kit"):Hint=="Supply"?TEXT("Search cache"):
            Hint=="Well"?TEXT("Inspect well and pump water"):Hint=="Field"?TEXT("Inspect planting bed"):
            Hint=="Lab"?TEXT("Analyze seeds"):Hint=="Hatch"?TEXT("Deliver samples"):Hint=="Sample"?TEXT("Collect sample"):
            Hint=="Annex"?TEXT("Warehouse console"):Hint=="Dwelling"?TEXT("Bedside console"):
            Hint=="Basin"?TEXT("Operate"):Hint=="Store"?TEXT("Deposit pack"):TEXT("Inspect");
        Tip=Hint=="Empty" ? TEXT("Cache depleted") : FString::Printf(TEXT("E    %s"),Action);
        if (Hint=="Restock") Tip=TEXT("Armory restocking");
        if (Hint=="Sentry") Tip=TEXT("E    Recover sentry");
        if (Hint=="CityRelay" || Hint=="Gate" || Hint=="CitySupply") Tip=TEXT("E    ")+PC->InteractionDetail();
        if (Hint=="Vault") Tip=TEXT("W + Space    Vault");
    }
    else if (PC->CanEnterRover()) Tip=FString::Printf(TEXT("F   Board %s"),PC->GetRover()->Callsign());
    else if (Hot) Tip=TEXT("Overheated   /   Cooling");
    else if (Kit->IsReloading()) Tip=TEXT("Reloading");
    else if (!Blade && !Beam && !Kit->GetMagazine()) Tip=Kit->GetReserve()?TEXT("R    Reload"):TEXT("Out of ammo");
    if (!Tip.IsEmpty())
    {
        FString Button;
        for (const TCHAR* Tag : {TEXT("E"),TEXT("F"),TEXT("R")})
        {
            if (Tip.RemoveFromStart(FString(Tag)+TEXT(" ")))
            {
                Button=Tag;
                Tip.TrimStartInline();
                break;
            }
        }
        float Width,Height;
        GetTextSize(Tip,Width,Height,Font,.99f);
        const float Offset=Button.IsEmpty()?0.f:43.f;
        const float Limit=FMath::Clamp(W*.86f/S-Offset,1.f,480.f);
        const float Span=FMath::Min(Width,Limit)+Offset+23;
        Sight.Block(-Span*.5f,29,Span,29,Ink);
        if (!Button.IsEmpty()) Sight.Key(Button,7-Span*.5f,35,Mint,37);
        Sight.Label(Tip,10+Offset-Span*.5f,43,.99f,Hot?Red:Cream,0,Limit);
    }
}
