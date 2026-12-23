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
    if (!Canvas || !PC || (PC->Terminal && (PC->Terminal->Modal() ||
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
    if (!PC->Exploring())
    {
        if (bHintsOpen)
        {
            // Keep well reserves separate from the sealed cans in the depot.
            // Lower corners stay clear of the central placement prompt.
            const float Unit=FMath::Clamp(FMath::Min(W/1520.f,H/850.f),.57f,1.6f);
            const GreylineField::FPlate Strip{*this,20.f*Unit,H-86.f*Unit,Unit};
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
    const auto* Kit=PC->GetExpeditionLoadout();
    if (!Kit || PC->IsDriving() || PC->IsJetpackActive()) return;
    using GreylineField::FPlate;
    const auto Ink=GreylineField::Ink, Cream=GreylineField::Paper, Mint=GreylineField::Aqua,
        Gold=GreylineField::Amber, Red=GreylineField::Danger, Quiet=GreylineField::Muted;
    const float S=FMath::Clamp(FMath::Min(W/1100.f,H/625.f),.75f,1.65f);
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
        Sheet.Block(-279,-125,558,326,Ink);
        Sheet.Key(TEXT("04"),-269,-110,Gold,27);
        Sheet.Label(TEXT("FIELD KIT"),-232,-102,1.28f,Cream);
        Sheet.Label(TEXT("LMB   Select      RMB   Close"),268,-102,.91f,Quiet,1);
        Sheet.Block(-269,-85,538,1,GreylineField::Track);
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
            const float U=I*99-199.f;
            Sheet.Label(Names[I],U,105,.92f,Quiet);
            Sheet.Label(FString::FromInt(Kit->GetCarryQuantity(Goods[I])),U+89,105,1.02f,Cream,1,40);
        }
        Sheet.Label(FString::Printf(TEXT("HP  %.0f / 100"),Kit->GetHealth()),269,105,.96f,Mint,1);
        for (int32 I=0;I<FCitySupplyInfo::FoodSlots;++I)
        {
            const auto& Food=FCitySupplyInfo::Get(ECitySupply(I));
            const int32 Count=Kit->GetCarryQuantity(Food.Id);
            const bool Focused=Hover==6+I;
            const bool Usable=Count && Kit->GetHealth()<100.f && !Kit->IsReloading();
            const auto Tile=PC->KitTile(6+I,W,H,Unit);
            const FPlate Slot{*this,float(Tile.X)-51*Unit,float(Tile.Y)-28*Unit,Unit};
            Slot.Block(0,0,102,56,Focused?GreylineField::Track:GreylineField::Slate);
            Slot.Block(0,0,102,2,Focused?Gold:Usable?Mint:GreylineField::Track);
            Slot.Label(Food.Label,7,16,1.f,Count?Cream:Quiet,0,88);
            Slot.Label(FString::Printf(TEXT("x%d"),Count),7,39,.95f,Count?Gold:Quiet,0,34);
            Slot.Label(Focused && Usable?(I==0?TEXT("Drink"):TEXT("Eat")):
                FString::Printf(TEXT("+%d HP"),Food.Restore),95,39,.91f,Usable?Mint:Quiet,1,54);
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
    const float HP=Kit->GetHealth();
    const float Bottom=H-21*S;
    const auto Pulse=HP<=30?Red:Mint;
    const FPlate Vitals{*this,22*S,Bottom-49*S,S};
    Vitals.Block(0,0,163,49,Ink);
    Vitals.Block(10,17,14,4,Pulse);
    Vitals.Block(15,12,4,14,Pulse);
    Vitals.Label(FString::FromInt(FMath::CeilToInt(HP)),32,18,1.45f,Cream);
    Vitals.Key(TEXT("H"),82,10,Kit->GetMedkits()?Mint:Quiet);
    Vitals.Label(TEXT("MED"),105,18,.82f,Quiet);
    Vitals.Label(FString::FromInt(Kit->GetMedkits()),153,18,1.f,Cream,1,22);
    Vitals.Gauge(10,35,143,10,HP*.01f,Pulse);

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
    else if (PC->CanEnterRover()) Tip=FString::Printf(TEXT("G   Board %s"),PC->GetRover()->Callsign());
    else if (Hot) Tip=TEXT("Overheated   /   Cooling");
    else if (Kit->IsReloading()) Tip=TEXT("Reloading");
    else if (!Blade && !Beam && !Kit->GetMagazine()) Tip=Kit->GetReserve()?TEXT("R    Reload"):TEXT("Out of ammo");
    if (!Tip.IsEmpty())
    {
        FString Button;
        for (const TCHAR* Tag : {TEXT("E"),TEXT("G"),TEXT("R")})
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
