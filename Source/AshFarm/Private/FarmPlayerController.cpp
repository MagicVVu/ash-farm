#include "FarmPlayerController.h"
#include "ItemFoley.h"
#include "CitySupplies.h"
#include "FarmGlazing.h"
#include "FarmVRRig.h"
#include "Farmstead.h"
#include "CitySiege.h"
#include "NightWatch.h"
#include "CombatSubsystem.h"
#include "CharacterAppearanceComponent.h"
#include "ExpeditionCache.h"
#include "ExpeditionLoadout.h"
#include "SeedLab.h"
#include "FarmTerminal.h"
#include "FarmGate.h"
#include "HandPump.h"
#include "EclipseBasin.h"
#include "AshFarmInventorySubsystem.h"
#include "AshFarmWarehouse.h"
#include "Engine/GameInstance.h"
#include "FarmDisaster.h"
#include "GreylineRover.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "FarmInteractable.h"
#include "GreylineConsole.h"
#include "FarmEventHUD.h"
#include "FarmBuildingSubsystem.h"
#include "FarmBuilding.h"
#include "PlantBed.h"
#include "PlantBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Engine/Engine.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "BasinPopulation.h"
#include "BasinAnimal.h"
#include "CombatTypes.h"

void AFarmPlayerController::FarmCharacter(FName Look)
{
#if !UE_BUILD_SHIPPING
    auto* Appearance=GetPawn()?GetPawn()->FindComponentByClass<UCharacterAppearanceComponent>():nullptr;
    if (!Appearance) return;
    if (Look.ToString().Equals(TEXT("SWAT"),ESearchCase::IgnoreCase))
        Appearance->SetLook(EGreylineCharacterLook::SWAT);
    else if (Look.ToString().Equals(TEXT("Astronaut"),ESearchCase::IgnoreCase))
        Appearance->SetLook(EGreylineCharacterLook::Astronaut);
#endif
}

void AFarmPlayerController::FarmMask()
{
    if (!GetPawn() || IsDriving() || IsIncapacitated() || bKitMenu || (Terminal && Terminal->Modal())) return;
    if (auto* Appearance=GetPawn()->FindComponentByClass<UCharacterAppearanceComponent>())
        Appearance->ToggleMask();
}

void AFarmPlayerController::FarmDisaster(FName Type, int32 Minutes)
{
#if !UE_BUILD_SHIPPING
    auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
    if (!Hazards) return;
    if (Type=="End") Hazards->EndDisaster();
    else if (!Hazards->Trigger(Type, Minutes) && Terminal)
        Terminal->Notify(Hazards->GetLastMessage());
#endif
}

UExpeditionLoadoutComponent* AFarmPlayerController::EnsureLoadout(APawn* InPawn) const
{
    if (!IsValid(InPawn)) return nullptr;
    if (!InPawn->FindComponentByClass<UCharacterAppearanceComponent>())
    {
        auto* Appearance=NewObject<UCharacterAppearanceComponent>(InPawn,TEXT("CharacterAppearance"));
        if (Appearance) Appearance->RegisterComponent();
    }
    if (auto* Existing=InPawn->FindComponentByClass<UExpeditionLoadoutComponent>()) return Existing;
    auto* Loadout=NewObject<UExpeditionLoadoutComponent>(InPawn,TEXT("ExpeditionLoadout"));
    if (Loadout) Loadout->RegisterComponent();
    return Loadout;
}

void AFarmPlayerController::BeginPlay()
{
    Super::BeginPlay();
    EnsureLoadout(GetPawn());
    if (!IsLocalPlayerController() || !GetLocalPlayer()) return;
    // PIE can attach stereo after BeginPlay. Never opt a flat viewport into VR.
    bAwaitingStereo = UFarmVRRig::MayStart(*this);
    bStereoOnly = bAwaitingStereo && PLATFORM_ANDROID;
    if (!bAwaitingStereo || !TryStartVR()) CreateDesktopTerminal();
    if (UGameplayStatics::GetCurrentLevelName(this,true)==TEXT("Main") &&
        !IsRunningCommandlet() && !IsRunningDedicatedServer())
    {
        if (GetWorld()->WorldType==EWorldType::Game || VRRig || bAwaitingStereo) StartArrival();
        else if (!FApp::IsUnattended()) OfferControls();
    }
}

void AFarmPlayerController::CreateDesktopTerminal()
{
    if (bStereoOnly) return;
    auto* Type = LoadClass<UFarmTerminal>(nullptr, TEXT("/Game/0_/UI/WBP_Greyline.WBP_Greyline_C"));
    if (!Type) return;
    Terminal = CreateWidget<UFarmTerminal>(this, Type);
    if (Terminal)
    {
        Terminal->AddToViewport();
        Terminal->ActivateWidget();
        SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    }
}

void AFarmPlayerController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    EnsureLoadout(InPawn);
    if (bAwaitingStereo && HasActorBegunPlay() && !Terminal && !TryStartVR())
        CreateDesktopTerminal();
}

void AFarmPlayerController::OnUnPossess()
{
    RemoveInjury();
    RemoveArrival();
    CloseKit();
    if (VRRig) bAwaitingStereo = true;
    StopVR();
    Super::OnUnPossess();
}

void AFarmPlayerController::OpenInventory()
{
    ToggleKit();
}


AFarmPlayerController::AFarmPlayerController()
{
    PrimaryActorTick.bCanEverTick = true;
    bShowMouseCursor = true;
    bEnableClickEvents = true;
}

void AFarmPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (!IsLocalPlayerController())
    {
        return;
    }

    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
    UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if (!ensure(Input && Subsystem))
    {
        return;
    }

    FarmMapping = NewObject<UInputMappingContext>(this, TEXT("FarmInputMapping"));
    auto AddAction = [this](const TCHAR* Name, const FKey& Key) -> UInputAction*
    {
        UInputAction* Action = NewObject<UInputAction>(this, FName(Name));
        Action->ValueType = EInputActionValueType::Boolean;
        FarmMapping->MapKey(Action, Key);
        return Action;
    };

    SelectAction = AddAction(TEXT("FarmSelect"), EKeys::LeftMouseButton);
    ContextAction = AddAction(TEXT("FarmContext"), EKeys::RightMouseButton);
    InteractAction = AddAction(TEXT("FarmInteract"), EKeys::E);
    PanForwardAction = AddAction(TEXT("FarmPanForward"), EKeys::W);
    PanBackwardAction = AddAction(TEXT("FarmPanBackward"), EKeys::S);
    PanLeftAction = AddAction(TEXT("FarmPanLeft"), EKeys::A);
    PanRightAction = AddAction(TEXT("FarmPanRight"), EKeys::D);
    ZoomInAction = AddAction(TEXT("FarmZoomIn"), EKeys::MouseScrollUp);
    ZoomOutAction = AddAction(TEXT("FarmZoomOut"), EKeys::MouseScrollDown);
    BuildAction = AddAction(TEXT("FarmBuild"), EKeys::I);
    UpgradeAction = AddAction(TEXT("FarmUpgrade"), EKeys::U);
    CancelBuildAction = AddAction(TEXT("FarmCancelBuild"), EKeys::Escape);
    ExploreAction = AddAction(TEXT("FarmExploreView"), EKeys::V);

    Input->BindAction(SelectAction, ETriggerEvent::Started, this, &AFarmPlayerController::HandleSelect);
    Input->BindAction(AddAction(TEXT("FarmSentry"),EKeys::T),ETriggerEvent::Started,this,&AFarmPlayerController::CycleSentry);
    Input->BindAction(ContextAction, ETriggerEvent::Started, this, &AFarmPlayerController::HandleContext);
    auto* Sprint = AddAction(TEXT("FarmSprint"), EKeys::LeftShift);
    auto* Kit = AddAction(TEXT("FarmKit"), EKeys::MiddleMouseButton);
    for (auto Event : {ETriggerEvent::Completed, ETriggerEvent::Canceled})
    {
        Input->BindAction(SelectAction, Event, this, &AFarmPlayerController::StopFire);
        Input->BindAction(Sprint, Event, this, &AFarmPlayerController::ReleaseSprint);
    }
    Input->BindAction(AddAction(TEXT("FarmReload"), EKeys::R), ETriggerEvent::Started, this, &AFarmPlayerController::ReloadWeapon);
    Input->BindAction(AddAction(TEXT("FarmHeal"), EKeys::H), ETriggerEvent::Started, this, &AFarmPlayerController::HealPlayer);
    Input->BindAction(Kit, ETriggerEvent::Started, this, &AFarmPlayerController::PressKit);
    Input->BindAction(Kit, ETriggerEvent::Completed, this, &AFarmPlayerController::ReleaseKit);
    Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AFarmPlayerController::HandleInteract);
    Input->BindAction(PanForwardAction, ETriggerEvent::Triggered, this, &AFarmPlayerController::PanForward);
    Input->BindAction(PanBackwardAction, ETriggerEvent::Triggered, this, &AFarmPlayerController::PanBackward);
    Input->BindAction(PanLeftAction, ETriggerEvent::Triggered, this, &AFarmPlayerController::PanLeft);
    Input->BindAction(PanRightAction, ETriggerEvent::Triggered, this, &AFarmPlayerController::PanRight);
    Input->BindAction(ZoomInAction, ETriggerEvent::Started, this, &AFarmPlayerController::ZoomIn);
    Input->BindAction(ZoomOutAction, ETriggerEvent::Started, this, &AFarmPlayerController::ZoomOut);
    Input->BindAction(BuildAction, ETriggerEvent::Started, this, &AFarmPlayerController::HandleBuild);
    Input->BindAction(UpgradeAction, ETriggerEvent::Started, this, &AFarmPlayerController::HandleUpgrade);
    Input->BindAction(CancelBuildAction, ETriggerEvent::Started, this, &AFarmPlayerController::HandleCancelBuild);
    Input->BindAction(ExploreAction, ETriggerEvent::Started, this, &AFarmPlayerController::FarmExplore);
    Input->BindAction(AddAction(TEXT("FarmFirstPersonView"), EKeys::G), ETriggerEvent::Started, this, &AFarmPlayerController::FarmFirstPerson);
    Input->BindAction(AddAction(TEXT("FarmMaskToggle"), EKeys::K), ETriggerEvent::Started, this, &AFarmPlayerController::FarmMask);
    Input->BindAction(AddAction(TEXT("FarmInventory"), EKeys::B), ETriggerEvent::Started, this, &AFarmPlayerController::OpenInventory);
    Input->BindAction(AddAction(TEXT("FarmRover"), EKeys::F), ETriggerEvent::Started, this, &AFarmPlayerController::ToggleRover);
    auto* Space = AddAction(TEXT("FarmBrake"), EKeys::SpaceBar);
    Input->BindAction(Space, ETriggerEvent::Started, this, &AFarmPlayerController::HandleJump);
    Input->BindAction(Space, ETriggerEvent::Triggered, this, &AFarmPlayerController::HandleSpace);
    Input->BindAction(Space, ETriggerEvent::Completed, this, &AFarmPlayerController::StopJump);
    Input->BindAction(Space, ETriggerEvent::Canceled, this, &AFarmPlayerController::StopJump);
    Input->BindAction(Sprint, ETriggerEvent::Triggered, this, &AFarmPlayerController::HandleSprint);
    Input->BindAction(AddAction(TEXT("FarmJetpack"), EKeys::J), ETriggerEvent::Started, this, &AFarmPlayerController::ToggleJetpack);
    // A landing with Ctrl still held must not start a crouch. Only a fresh
    // press on foot starts one, while continuous input still controls descent.
    auto* Control = AddAction(TEXT("FarmDescend"), EKeys::LeftControl);
    FarmMapping->MapKey(Control, EKeys::RightControl);
    Input->BindAction(Control, ETriggerEvent::Started, this, &AFarmPlayerController::BeginCrouch);
    Input->BindAction(Control, ETriggerEvent::Triggered, this, &AFarmPlayerController::HandleDescend);
    for (auto Event : {ETriggerEvent::Completed, ETriggerEvent::Canceled})
        Input->BindAction(Control, Event, this, &AFarmPlayerController::ReleaseCrouch);
    int32 Number = 1;
    for (const FKey& Key : {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five})
    {
        auto* GearAction = AddAction(*FString::Printf(TEXT("FarmGear%d"),Number), Key);
        Input->BindAction(GearAction, ETriggerEvent::Started, this, &AFarmPlayerController::SelectGear, Number);
        ++Number;
    }
    if (!IsFarmVR()) Subsystem->AddMappingContext(FarmMapping, 0);
}

bool AFarmPlayerController::TraceFarmActor(FHitResult& Hit) const
{
    if (VRRig) return VRRig->Trace(Hit);
    FVector Origin;
    FVector Direction;
    if (!GetWorld() || IsDriving() || bJetpackActive) return false;
    if (Exploring())
    {
        if (GetViewTarget() != GetPawn()) return false;
        FRotator Look;
        GetPlayerViewPoint(Origin, Look);
        Direction = Look.Vector();
    }
    else if (!DeprojectMousePositionToWorld(Origin, Direction)) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FarmInteraction), true);
    Query.AddIgnoredActor(GetPawn());
    // Keep the eye-level interaction limit. Shoulder traces start behind the pawn.
    const double Reach = Exploring() && !bBuildMode ? (bFirstPerson ? 450.0 : 650.0) : 50000.0;
    const FVector End=Origin + Direction * Reach;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Origin, End, ECC_Visibility, Query)) return false;
    // Do not collect supplies through a pane or consume a knife hit as a pickup.
    if (Exploring() && !bBuildMode && Hit.GetActor() &&
        Hit.GetActor()->GetClass()->ImplementsInterface(UFarmInteractable::StaticClass()))
    {
        auto* Windows=GetWorld()->GetSubsystem<UFarmWindowSystem>();
        if (Windows && Windows->Intercept(Origin,End,Hit,true)) return false;
    }
    return true;
}

AActor* AFarmPlayerController::GetSelectedFarmActor() const
{
    AActor* Actor = SelectedActor.Get();
    return IsValid(Actor) && !Actor->IsActorBeingDestroyed() ? Actor : nullptr;
}

void AFarmPlayerController::ClearSelection()
{
    if (AActor* Previous = GetSelectedFarmActor())
    {
        IFarmInteractable::Execute_OnFarmDeselected(Previous, this);
    }
    SelectedActor.Reset();
    if (Terminal && !Terminal->Modal() && Terminal->GetPage() == "Inspect") Terminal->SelectionChanged();
}

bool AFarmPlayerController::SelectFarmActor(AActor* Actor)
{
    if (IsDriving() || bJetpackActive) return false;
    if (!IsValid(Actor) || Actor->IsActorBeingDestroyed()
        || Actor->GetWorld() != GetWorld()
        || !Actor->GetClass()->ImplementsInterface(UFarmInteractable::StaticClass()))
    {
        ClearSelection();
        return false;
    }
    if (GetSelectedFarmActor() == Actor)
    {
        if (Terminal) Terminal->SelectionChanged();
        return true;
    }
    ClearSelection();
    SelectedActor = Actor;
    IFarmInteractable::Execute_OnFarmSelected(Actor, this);
    if (Terminal) Terminal->SelectionChanged();
    return true;
}

bool AFarmPlayerController::InteractWithSelected()
{
    if (IsDriving() || bJetpackActive) return false;
    if (AActor* Actor = GetSelectedFarmActor())
    {
        IFarmInteractable::Execute_OnFarmInteracted(Actor, this);
        return true;
    }
    SelectedActor.Reset();
    if (Terminal && !Terminal->Modal() && Terminal->GetPage() == "Inspect") Terminal->SelectionChanged();
    return false;
}

void AFarmPlayerController::HandleSelect()
{
    if (IsVaulting()) return;
    if (IsIncapacitated() || bJetpackActive || (Terminal && Terminal->Modal())) return;
    if (IsDriving())
    {
        // Only a new press while seated arms the cannon, never an inherited held key.
        bVehicleShot = bVehicleTriggerHeld = true;
        return;
    }
    if (bKitMenu) return;
    if (HasFieldControl())
    {
        auto* Kit=GetExpeditionLoadout();
        if ((!Kit || Kit->IsHolstered() || Kit->GetWeapon()==EFieldWeapon::Knife) && UseFieldTarget(false)) return;
        if (Kit && Kit->IsHolstered()) return;
        if (!Kit || HealTime>0.f || ReachTime>0.f) return;
        bTriggerHeld=Kit->GetWeapon()==EFieldWeapon::Rifle || Kit->GetWeapon()==EFieldWeapon::Laser;
        Kit->Fire();
        return;
    }
    if (Exploring() && Terminal && Terminal->GetPage()=="Inspect")
    {
        ClearSelection();
        return;
    }
    FHitResult Hit;
    if (bBuildMode)
    {
        if (MountGhost)
        {
            UpdateBuildPreview();
            auto* Watch=ANightWatch::Find(GetWorld());
            if (bBuildPreviewValid && Watch && Watch->Deploy(BuildPreviewLocation,MountGhost->IsLaser()))
            {
                CancelBuildMode();
                if (Terminal) Terminal->Notify(TEXT("Sentry online    /    Unlimited ammunition"));
            }
            return;
        }
        if (bBuildPreviewValid && TraceFarmActor(Hit) && Hit.GetActor()
            && Hit.GetActor()->ActorHasTag(TEXT("FarmGround")))
        {
            if (bDelegateBuild && Terminal)
            {
                auto* D=GetWorld()->GetSubsystem<UFarmDispatch>();
                Terminal->Notify(D && D->Submit(BuildRecipeId,nullptr,Hit.Location)?TEXT("Construction order placed"):TEXT("Site unavailable"));
            }
            else BuildAt(Hit.Location, BuildRecipeId);
        }
        CancelBuildMode();
        return;
    }
    AActor* Target = TraceFarmActor(Hit) ? Hit.GetActor() : nullptr;
    if (Cast<AFarmGate>(Target)) IFarmInteractable::Execute_OnFarmInteracted(Target,this);
    else SelectFarmActor(Target);
}

UExpeditionLoadoutComponent* AFarmPlayerController::GetExpeditionLoadout() const
{
    const APawn* ControlledPawn=GetPawn();
    return ControlledPawn ? ControlledPawn->FindComponentByClass<UExpeditionLoadoutComponent>() : nullptr;
}

void AFarmPlayerController::CombatProbe()
{
#if !UE_BUILD_SHIPPING
    TArray<FString> Lines;
    auto Add=[&](const TCHAR* Key,bool Value){ Lines.Add(FString::Printf(TEXT("  \"%s\": %s"),Key,Value?TEXT("true"):TEXT("false"))); };
    auto* Kit=GetExpeditionLoadout();
    Add(TEXT("pawn_loadout"),Kit!=nullptr);
    const bool bReturnToMap=!Exploring();
    if (bReturnToMap) FarmExplore();
    TArray<AActor*> Caches;
    UGameplayStatics::GetAllActorsOfClass(GetWorld(),AExpeditionCache::StaticClass(),Caches);
    Add(TEXT("cache_count"),Caches.Num()>=3);
    AExpeditionCache* City=nullptr;
    AExpeditionCache* Armory=nullptr;
    for (AActor* Actor:Caches)
    {
        auto* Cache=CastChecked<AExpeditionCache>(Actor);
        if (Cache->CacheId=="CityWestSupply") City=Cache;
        if (Cache->CacheId=="FarmArmory") Armory=Cache;
    }
    Add(TEXT("city_cache"),City!=nullptr);
    if (City && Kit) IFarmInteractable::Execute_OnFarmInteracted(City,this);
    Add(TEXT("rifle_loot"),Kit && Kit->HasRifle());
    Add(TEXT("ammo_loot"),Kit && Kit->GetAmmo()>=30);
    if (Armory && Kit) IFarmInteractable::Execute_OnFarmInteracted(Armory,this);
    Add(TEXT("armory_ready"),Armory && Armory->RestockRemaining()>0.f && Kit &&
        Kit->Owns(EFieldWeapon::Launcher) && Kit->Owns(EFieldWeapon::Laser));
    ABasinPopulation* Population=nullptr;
    if (TActorIterator<ABasinPopulation> It(GetWorld()); It) Population = *It;
    const bool bMawReady=Population && Population->EnsureCombatProbeMaw();
    Add(TEXT("maw_ready"),bMawReady);
    ABasinAnimal* Maw=nullptr;
    for(TActorIterator<ABasinAnimal> It(GetWorld());It;++It)
        if(It->GetSpecies()==TEXT("Maw") && It->IsLeader()){Maw=*It;break;}
    Add(TEXT("maw_leader"),Maw!=nullptr);
    const FName TrophyId=Maw ? FName(*FString::Printf(TEXT("MawTrophy_%d"),Maw->GetClanId())) : NAME_None;
    for(int32 I=0;I<15 && IsValid(Maw) && !Maw->IsDefeated();++I) Maw->ApplyCombatHit(35.f,GetPawn());
    Add(TEXT("maw_defeated"),Maw && (!IsValid(Maw) || Maw->IsDefeated() || Maw->IsActorBeingDestroyed()));
    TArray<AActor*> TrophyCaches;
    UGameplayStatics::GetAllActorsOfClass(GetWorld(),AExpeditionCache::StaticClass(),TrophyCaches);
    AExpeditionCache* Trophy=nullptr;
    int32 Matching=0;
    for(AActor* Actor:TrophyCaches)
    {
        auto* Cache=CastChecked<AExpeditionCache>(Actor);
        if(!TrophyId.IsNone() && Cache->CacheId==TrophyId) { Trophy=Cache; ++Matching; }
    }
    Add(TEXT("one_trophy_cache"),Matching==1);
    const int32 Packed=Kit ? Kit->GetCarryQuantity(TEXT("Maw_Trophy")) : 0;
    if(Trophy && Kit) IFarmInteractable::Execute_OnFarmInteracted(Trophy,this);
    Add(TEXT("trophy_loot"),Kit && Kit->GetCarryQuantity(TEXT("Maw_Trophy"))==Packed+1);
    AAshFarmWarehouse* Warehouse=nullptr;
    if (TActorIterator<AAshFarmWarehouse> It(GetWorld()); It) Warehouse = *It;
    auto* Inventory=GetGameInstance()?GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>():nullptr;
    const int32 Previous=Inventory ? Inventory->GetQuantity(TEXT("Maw_Trophy")) : 0;
    if(Warehouse) IFarmInteractable::Execute_OnFarmInteracted(Warehouse,this);
    Add(TEXT("trophy_deposit"),Inventory && Inventory->GetQuantity(TEXT("Maw_Trophy"))==Previous+Packed+1);
    if (bReturnToMap && Exploring()) FarmExplore();
    const FString Path=FPaths::ProjectSavedDir()/TEXT("Combat/runtime-probe.json");
    if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true) ||
        !FFileHelper::SaveStringToFile(TEXT("{\n")+FString::Join(Lines,TEXT(",\n"))+TEXT("\n}\n"),*Path,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogTemp,Error,TEXT("Could not save combat probe to %s"),*Path);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("COMBAT_PROBE %s"),*Path);
#endif
}

bool AFarmPlayerController::FireExpeditionRifle()
{
    auto* Loadout=GetExpeditionLoadout();
    return HasFieldControl() && Loadout && Loadout->GetWeapon()==EFieldWeapon::Rifle && Loadout->Fire();
}

bool AFarmPlayerController::DepositExpeditionPack(FName ResourceId)
{
    auto* Loadout=GetExpeditionLoadout();
    if (!Loadout || !GetGameInstance()) return false;
    auto* Inventory=GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    if (!Inventory) return false;
    const int32 Held=Loadout->GetCarryQuantity(ResourceId);
    const int32 Accepted=Loadout->Deposit(Inventory,ResourceId);
    if (Accepted>0) ItemFoley::Pick(this,ResourceId,.5f);
    if (Terminal) Terminal->Notify(Accepted>0 ? FString::Printf(TEXT("Stored %s x%d   /   %d in pack"),*Inventory->ResourceLabel(ResourceId),Accepted,Held-Accepted) : TEXT("Pack empty or storage full"));
    return Accepted>0;
}

bool AFarmPlayerController::UseFieldTarget(bool bSecondary)
{
    if (auto* Supplies=GetWorld()->GetSubsystem<UCitySupplies>(); Supplies && Supplies->Focus(*this,AimDetail,true))
    {
        StartReach();
        return true;
    }
    if (bSecondary)
    {
        // A nearby lift must not steal E when a shelf item is under the reticle.
        if (Terminal && Terminal->VisitEast()) return true;
        if (Farmstead::UseLift(GetPawn())) return true;
        if (IsValid(Basin) && Basin->Interact(this)) { StartReach(); return true; }
    }
    FHitResult Hit;
    AActor* Target=TraceFarmActor(Hit) ? Hit.GetActor() : nullptr;
    if (IsValid(Target) && Target->GetClass()->ImplementsInterface(UFarmInteractable::StaticClass()))
    {
        StartReach();
        if (auto* Bed=Cast<APlantBed>(Target); Bed && Bed->CurrentPlant && Bed->CurrentPlant->IsMature())
        {
            if (!Bed->HarvestToHand() && Terminal) Terminal->Notify(TEXT("Use 1 or 2 to clear your hand first"));
            return true;
        }
        // Loot has no inspection page. Selecting a crate would open the stock ledger.
        if (Target->IsA<AExpeditionCache>() || Target->IsA<ACityRelay>() || Target->IsA<AWatchGun>() || Target->IsA<AFarmGate>())
            IFarmInteractable::Execute_OnFarmInteracted(Target,this);
        else if (SelectFarmActor(Target) && (bSecondary || Target->IsA<AAshFarmWarehouse>()))
            InteractWithSelected();
        return true;
    }
    if (IsValid(Basin) && Basin->CanUsePointer(this,bSecondary) && Basin->Interact(this))
    {
        StartReach();
        return true;
    }
    return false;
}

void AFarmPlayerController::HandleContext()
{
    if (IsVaulting()) return;
    if (bKitMenu) { CloseKit(); return; }
    if (IsIncapacitated() || bJetpackActive || (Terminal && Terminal->Modal())) return;
    if (IsDriving()) return;
    if (bBuildMode) { CancelBuildMode(); return; }
    if (Exploring())
    {
        if (Terminal && Terminal->GetPage()=="Inspect") { ClearSelection(); return; }
        if (bAiming) { StopAim(); return; }
        const auto* Kit=GetExpeditionLoadout();
        if (!HasFieldControl() || !Kit || Kit->IsHolstered() || Kit->GetWeapon()==EFieldWeapon::Knife ||
            Kit->IsReloading() || HealTime>0.f || ReachTime>0.f) return;
        // A held Shift must be released before it can cancel the new sight.
        bSprintBlocked = bSprinting || bSprintRequested || IsInputKeyDown(EKeys::LeftShift);
        bSprintRequested = bSprinting = false;
        ApplyTravelView();
        if (!bFirstPerson && AimAlpha==0.f && ExploreArm.IsValid() && ExploreCamera.IsValid())
        {
            ShoulderDistance=ExploreArm->TargetArmLength;
            ShoulderBaseFov=ExploreCamera->FieldOfView;
        }
        bAiming=true;
        SyncFirstPersonInput();
        return;
    }
    FHitResult Hit;
    if (!TraceFarmActor(Hit)) return;
    if (AActor* Actor = Hit.GetActor(); IsValid(Actor)
        && Actor->GetClass()->ImplementsInterface(UFarmInteractable::StaticClass()))
    {
        if (Actor->IsA<AFarmGate>()) IFarmInteractable::Execute_OnFarmInteracted(Actor,this);
        else if (SelectFarmActor(Actor)) InteractWithSelected();
    }
    else SetFarmDestination(Hit.Location);
}

bool AFarmPlayerController::SetFarmDestination(FVector Destination)
{
    if (IsDriving() || bJetpackActive || IsVaulting() || IsIncapacitated() || bKitMenu ||
        (Terminal && Terminal->Modal()) || !IsValid(GetPawn()) || Destination.ContainsNaN())
    {
        bMovingToDestination = false;
        return false;
    }
    MoveDestination = Destination;
    bMovingToDestination = true;
    return true;
}

void AFarmPlayerController::HandleInteract()
{
    if (IsVaulting()) return;
    if (IsDriving() || bJetpackActive || bKitMenu || bBuildMode || IsIncapacitated() || (Terminal && Terminal->Modal())) return;
    if (HasFieldControl()) UseFieldTarget(true);
    else InteractWithSelected();
}

AFarmBuilding* AFarmPlayerController::BuildAt(FVector Location, FName RecipeId)
{
    if (IsDriving() || bJetpackActive) return nullptr;
    UFarmBuildingSubsystem* Buildings = GetWorld() ? GetWorld()->GetSubsystem<UFarmBuildingSubsystem>() : nullptr;
    auto* Built=Buildings ? Buildings->Build(RecipeId, Location) : nullptr;
    if (Built) ItemFoley::Use(this,"Materials");
    return Built;
}

bool AFarmPlayerController::UpgradeSelectedBed()
{
    if (IsDriving() || bJetpackActive) return false;
    UFarmBuildingSubsystem* Buildings = GetWorld() ? GetWorld()->GetSubsystem<UFarmBuildingSubsystem>() : nullptr;
    APlantBed* Bed = Cast<APlantBed>(GetSelectedFarmActor());
    if (!Buildings || !Bed || !Buildings->InstallGreenhouse(Bed)) return false;
    ItemFoley::Use(this,"Materials");
    return true;
}

void AFarmPlayerController::CycleSentry()
{
    BeginSentry(MountGhost && !MountGhost->IsLaser());
}

void AFarmPlayerController::BeginSentry(bool Laser)
{
    if (IsDriving() || IsIncapacitated() || bKitMenu || bJetpackActive || IsVaulting() ||
        (Terminal && Terminal->Modal()) || !ANightWatch::Find(GetWorld())) return;
    if (bBuildMode) CancelBuildMode();
    ClearSelection();
    StopFire();
    StopAim();
    MountGhost=GetWorld()->SpawnActor<AWatchGun>(FVector(0,0,-2000),FRotator::ZeroRotator);
    if (!MountGhost) return;
    MountGhost->Assemble(Laser,true);
    bBuildMode=true;
    bDelegateBuild=false;
    BuildRecipeId=Laser?"WatchBeam":"WatchMG";
    UpdateBuildPreview();
}

void AFarmPlayerController::HandleBuild()
{
    if (IsVaulting()) return;
    if (IsIncapacitated() || bKitMenu) return;
    if (IsDriving() || bJetpackActive) return;
    if (bBuildMode)
    {
        CancelBuildMode();
        return;
    }
    if (Exploring() && Terminal && Terminal->GetPage()=="Inspect") ClearSelection();
    StopFire();
    StopAim();
    bBuildMode = true;
    BuildRecipeId = TEXT("Shelter");
}

void AFarmPlayerController::HandleCancelBuild()
{
    if (bKitMenu) { CloseKit(); return; }
    if (bBuildMode) CancelBuildMode();
    else if (Terminal) Terminal->Command("Close");
}

void AFarmPlayerController::CancelBuildMode()
{
    if (MountGhost)
    {
        MountGhost->Destroy();
        MountGhost=nullptr;
    }
    MountHint.Reset();
    bBuildMode = false;
    bDelegateBuild=false;
    bBuildPreviewValid = false;
    PreviewExtent=FVector::ZeroVector;
}

bool AFarmPlayerController::ShelterFootprint(FVector& Base,FVector& Radius,bool& Available) const
{
    if (!bBuildMode || MountGhost || PreviewExtent.IsNearlyZero()) return false;
    Base=BuildPreviewLocation;
    Radius=PreviewExtent;
    Available=bBuildPreviewValid;
    return true;
}

void AFarmPlayerController::UpdateBuildPreview()
{
    FHitResult Hit;
    UFarmBuildingSubsystem* Buildings = GetWorld() ? GetWorld()->GetSubsystem<UFarmBuildingSubsystem>() : nullptr;
    bBuildPreviewValid = false;
    if (MountGhost)
    {
        const auto* Watch=ANightWatch::Find(GetWorld());
        const bool Laser=MountGhost->IsLaser();
        const bool Ground=Watch && TraceFarmActor(Hit) && Hit.ImpactNormal.Z>.93 && FMath::Abs(Hit.ImpactPoint.Z)<30 &&
            (!Exploring() || (GetPawn() && FVector::DistSquared(GetPawn()->GetActorLocation(),Hit.ImpactPoint)<1300.*1300.));
        const FString Problem=Ground ? Watch->SiteError(Hit.ImpactPoint,Laser) : TEXT("Aim at level ground nearby");
        MountGhost->SetActorHiddenInGame(!Ground);
        bBuildPreviewValid=Problem.IsEmpty();
        if (Ground)
        {
            BuildPreviewLocation=Hit.ImpactPoint;
            MountGhost->SetActorLocationAndRotation(BuildPreviewLocation,FRotator(0,Watch->GetGate().X<0?180:0,0));
            MountGhost->SetIndicator(bBuildPreviewValid);
        }
        MountHint=FString::Printf(TEXT("%s   /   %d materials     T  Switch     RMB  Cancel     %s"),
            Laser?TEXT("Laser"):TEXT("Auto MG"),AWatchGun::Cost(Laser),bBuildPreviewValid?TEXT("LMB  Place"):*Problem);
        return;
    }
    MountHint=TEXT("Shelter     Aim at open ground     RMB Cancel");
    PreviewExtent=FVector::ZeroVector;
    if (!Buildings || !TraceFarmActor(Hit) || !Hit.GetActor() || !Hit.GetActor()->ActorHasTag(TEXT("FarmGround"))) return;
    const FVector Extent = Buildings->GetPreviewExtent(BuildRecipeId);
    if (Extent.IsNearlyZero()) return;
    BuildPreviewLocation = Hit.Location;
    bBuildPreviewValid = Buildings->CanBuild(BuildRecipeId, BuildPreviewLocation);
    PreviewExtent=Extent;
    MountHint=bBuildPreviewValid?TEXT("Shelter     LMB Place     RMB Cancel"):
        TEXT("Shelter     Check the site and materials     RMB Cancel");
}

void AFarmPlayerController::HandleUpgrade()
{
    if (IsVaulting()) return;
    if (IsIncapacitated() || bKitMenu) return;
    UpgradeSelectedBed();
}

void AFarmPlayerController::Pan(const FVector& Direction)
{
    if (IsVaulting()) return;
    if (IsIncapacitated() || bKitMenu || (Terminal && (Terminal->Modal() ||
        (Exploring() && !Terminal->GetPage().IsNone())))) return;
    if (IsDriving())
    {
        DriveInput += FVector2D(Direction.X, Direction.Y);
        return;
    }
    bMovingToDestination = false;
    if (APawn* ControlledPawn = GetPawn())
    {
        const USpringArmComponent* Boom = ExploreArm.Get();
        const FVector Travel = Boom
            ? FRotator(0., Boom->GetComponentRotation().Yaw, 0.).RotateVector(Direction)
            : Direction;
        if (bJetpackActive) FlightInput += Travel;
        else ControlledPawn->AddMovementInput(Travel, 1.0f);
    }
}

void AFarmPlayerController::PanForward() { Pan(FVector::ForwardVector); }
void AFarmPlayerController::PanBackward() { Pan(-FVector::ForwardVector); }
void AFarmPlayerController::PanLeft() { Pan(-FVector::RightVector); }
void AFarmPlayerController::PanRight() { Pan(FVector::RightVector); }

void AFarmPlayerController::Zoom(float Delta)
{
    if (IsVaulting()) return;
    if (IsIncapacitated() || bKitMenu || (Terminal && Terminal->Modal())) return;
    if (bJetpackActive)
    {
        SelectGear(Gear + (Delta < 0.f ? 1 : -1));
        return;
    }
    if (IsDriving())
    {
        Rover->ChangeDistance(Delta);
        return;
    }
    if (Exploring())
    {
        if (auto* Kit=GetExpeditionLoadout(); Kit && HasFieldControl() && HealTime<=0.f)
        {
            StopFire();
            StopAim();
            Kit->Cycle(Delta<0 ? 1 : -1);
        }
        return;
    }
    if (APawn* ControlledPawn = GetPawn())
    {
        if (USpringArmComponent* Boom = ControlledPawn->FindComponentByClass<USpringArmComponent>())
        {
            Boom->TargetArmLength = FMath::Clamp(Boom->TargetArmLength + Delta, 400.0f, 5500.0f);
        }
    }
}

void AFarmPlayerController::ZoomIn() { Zoom(-100.0f); }
void AFarmPlayerController::ZoomOut() { Zoom(100.0f); }

void AFarmPlayerController::RegisterRover(AGreylineRover* Vehicle)
{
    Rover = Vehicle;
}

AGreylineRover* AFarmPlayerController::GetRover() const
{
    if (!IsDriving())
        if (auto* Vehicle=AGreylineRover::Nearby(Cast<ACharacter>(GetPawn()))) return Vehicle;
    return Rover.Get();
}

bool AFarmPlayerController::IsDriving() const
{
    return Rover.IsValid() && Rover->Occupied();
}

bool AFarmPlayerController::IsFirstPerson() const
{
    return IsFarmVR() || (IsDriving() ? Rover->InCabin() : bFirstPerson);
}

float AFarmPlayerController::GetRoverSpeedKmh() const
{
    return Rover.IsValid() ? Rover->SpeedKmh() : 0.f;
}

bool AFarmPlayerController::CanEnterRover() const
{
    return BoardableVehicle()!=nullptr;
}

AGreylineRover* AFarmPlayerController::BoardableVehicle() const
{
    if (!Rover.IsValid() || IsDriving() || bJetpackActive || bBuildMode || IsVaulting() || (Terminal && Terminal->Modal()))
        return nullptr;
    return AGreylineRover::Nearby(Cast<ACharacter>(GetPawn()));
}

void AFarmPlayerController::PrepareForKnockdown()
{
    ReleaseCrouch();
    // Hunger and thirst can incapacitate a player even while piloting or
    // looking at a terminal. Release camera and movement before extraction.
    CloseKit();
    EndVault();
    if (bJetpackActive) StopFlight(false);
    if (IsDriving())
    {
        Rover->Dismount(true);
        SetViewTarget(GetPawn());
        DriveInput = FVector2D::ZeroVector;
        bBrakeRequested = bVehicleShot = false;
    }
    if (Terminal)
    {
        const FName Page = Terminal->GetPage();
        if (!Page.IsNone() && Page!="Pause" && Page!="Summary") Terminal->Command("Close");
        else Terminal->Refresh();
    }
    SyncFirstPersonInput();
}

void AFarmPlayerController::ToggleRover()
{
    if (VRRig) return;
    if (IsVaulting()) return;
    if (IsIncapacitated() || bKitMenu) return;
    if (!Rover.IsValid() || bJetpackActive || bBuildMode || (Terminal && Terminal->Modal())) return;
    if (IsDriving())
    {
        if (!Rover->Dismount())
        {
            if (Terminal) Terminal->Notify(Rover->Aircraft() ? TEXT("Shift to brake. Hold Ctrl to land on clear ground.")
                : FMath::Abs(GetRoverSpeedKmh())>.972f ? TEXT("Hold Space to stop before exiting") : TEXT("No room to exit. Move the vehicle."));
            return;
        }
        SetViewTarget(GetPawn());
        NextAimCheck = 0.;
        if (Terminal) Terminal->Notify(FString::Printf(TEXT("%s parked"),Rover->Callsign()));
    }
    else
    {
        auto* Nearby=AGreylineRover::Nearby(Cast<ACharacter>(GetPawn()));
        if (Nearby && !StandForTravel()) return;
        if (!Nearby || !Nearby->Board(Cast<ACharacter>(GetPawn()), bFirstPerson))
        {
            if (Terminal) Terminal->Notify(TEXT("Move beside a vehicle and press F"));
            return;
        }
        Rover=Nearby;
        bMovingToDestination = false;
        RemoveJetpack();
        bSprinting = bSprintRequested = false;
        ApplyTravelView();
        AimHint = NAME_None;
        ClearSelection();
        SetViewTarget(Rover.Get());
        if (Terminal) Terminal->Notify(Rover->Armed() ? TEXT("Mouse to aim   /   LMB to fire   /   G for gun sight")
            : TEXT("MMB drag to look   /   Wheel to zoom   /   F to exit"));
    }
    DriveInput = FVector2D::ZeroVector;
    bBrakeRequested = false;
    StopFire();
    bVehicleShot = false;
    StopAim();
    ResetShoulderAim();
    PromptVehicle = BoardableVehicle();
    SyncFirstPersonInput();
    if (Terminal) Terminal->Refresh();
}

void AFarmPlayerController::UpdateRover(float DeltaSeconds)
{
    SyncFirstPersonInput();
    // The season clock supports 2x and 4x. Preserve real-time handling and stopping distance.
    const float Dt = DeltaSeconds / FMath::Max(.01f, UGameplayStatics::GetGlobalTimeDilation(GetWorld()));
    const bool bMenu = Terminal && !Terminal->GetPage().IsNone();
    if (!bMenu)
    {
        if (GetViewTarget()!=Rover.Get()) SetViewTarget(Rover.Get());
        float DX = 0.f, DY = 0.f;
        if (Rover->Armed() || IsInputKeyDown(EKeys::MiddleMouseButton)) GetInputMouseDelta(DX,DY);
        const int32 Yaw = IsInputKeyDown(EKeys::Right) - IsInputKeyDown(EKeys::Left);
        const int32 Pitch = IsInputKeyDown(EKeys::Up) - IsInputKeyDown(EKeys::Down);
        Rover->LookAround(Yaw*105.f*Dt + DX*.6f, Pitch*65.f*Dt + DY*.6f);
    }
    const float Vertical=float(int32(bBrakeRequested || IsInputKeyDown(EKeys::SpaceBar))-int32(IsInputKeyDown(EKeys::LeftControl)));
    Rover->SetFlightAndFire(bMenu?0.f:Vertical,!bMenu && (bVehicleTriggerHeld || bVehicleShot));
    bVehicleShot = false;
    Rover->Drive(Dt,bMenu?0.f:float(DriveInput.X),bMenu?0.f:float(DriveInput.Y),
        bMenu || (Rover->Aircraft()?IsInputKeyDown(EKeys::LeftShift):bBrakeRequested));
    if (bFirstPerson) Rover->PoseCabinHands(Gesture);
    DriveInput = FVector2D::ZeroVector;
    bBrakeRequested = false;
}

void AFarmPlayerController::RestoreFarmView()
{
    StopAim();
    ResetShoulderAim();
    LeaveFirstPerson();
    EndTravel();
    if (UCameraComponent* Camera = ExploreCamera.Get())
    {
        if (bFieldViewOffset) Camera->ClearAdditiveOffset();
        bFieldViewOffset = false;
        Camera->SetFieldOfView(SavedFov);
    }
    ExploreCamera.Reset();
    if (USpringArmComponent* Boom = ExploreArm.Get())
    {
        Boom->SetUsingAbsoluteRotation(bSavedAbsoluteRotation);
        Boom->SetRelativeRotation(SavedArmRotation);
        Boom->TargetArmLength = SavedArmLength;
        Boom->TargetOffset = SavedTargetOffset;
        Boom->SocketOffset = SavedSocketOffset;
        Boom->bDoCollisionTest = bSavedCollisionTest;
        Boom->bUsePawnControlRotation = bSavedUsePawnRotation;
    }
    ExploreArm.Reset();
    if (Terminal) Terminal->Refresh();
}

void AFarmPlayerController::FarmExplore()
{
    if (VRRig) return;
    if (IsVaulting()) return;
    if (IsIncapacitated()) return;
    CloseKit();
    StopFire();
    StopAim();
    ResetShoulderAim();
    if (IsDriving())
    {
        Rover->SetCabin(false);
        if (Terminal) Terminal->Refresh();
        return;
    }
    if (bFirstPerson)
    {
        LeaveFirstPerson();
        SetShoulderView(ShoulderDistance);
        if (Terminal) Terminal->Refresh();
        return;
    }
    if (ExploreArm.IsValid())
    {
        if (bJetpackActive)
        {
            if (Terminal) Terminal->Notify(TEXT("Hold Ctrl to land before switching to the farm view"));
            return;
        }
        if (StandForTravel()) RestoreFarmView();
        return;
    }
    USpringArmComponent* Boom = GetPawn() ? GetPawn()->FindComponentByClass<USpringArmComponent>() : nullptr;
    if (!Boom) return;
    ExploreArm = Boom;
    BeginTravel();
    if (Terminal) Terminal->Refresh();
    SavedArmRotation = Boom->GetRelativeRotation();
    SavedArmLength = Boom->TargetArmLength;
    SavedTargetOffset = Boom->TargetOffset;
    SavedSocketOffset = Boom->SocketOffset;
    bSavedCollisionTest = Boom->bDoCollisionTest;
    bSavedAbsoluteRotation = Boom->IsUsingAbsoluteRotation();
    bSavedUsePawnRotation = Boom->bUsePawnControlRotation;
    Boom->bUsePawnControlRotation = false;
    Boom->SetUsingAbsoluteRotation(true);
    bMovingToDestination=false;
    SetShoulderView(325.f);
    // Face the break in the viaduct. The map's north is world +X.
    Boom->SetWorldRotation(FRotator(-7., 0., 0.));
    if (UCameraComponent* Camera = GetPawn()->FindComponentByClass<UCameraComponent>())
    {
        ExploreCamera = Camera;
        SavedFov = Camera->FieldOfView;
        Camera->SetFieldOfView(90.f);
    }
}

void AFarmPlayerController::SetShoulderView(float Distance)
{
    if (USpringArmComponent* Boom = ExploreArm.Get())
    {
        Boom->bDoCollisionTest = true;
        Boom->TargetArmLength = Distance;
        Boom->TargetOffset = FVector(0., 0., ShoulderOffsetZ);
        Boom->SocketOffset = FVector(0., 44., 0.);
        FRotator Look = Boom->GetComponentRotation();
        Look.Pitch = FMath::Clamp(Look.Pitch, -72., 57.);
        Boom->SetWorldRotation(Look);
    }
}

void AFarmPlayerController::FarmBasin()
{
    FarmTide(0);
}

void AFarmPlayerController::FarmTide(int32 Stop)
{
#if !UE_BUILD_SHIPPING
    if (!IsValid(Basin) || !GetPawn() || IsDriving() || bJetpackActive || bBuildMode
        || (Terminal && !Terminal->GetPage().IsNone())) return;
    if (!bFirstPerson) FarmFirstPerson();
    if (USpringArmComponent* Boom = ExploreArm.Get())
    {
        bMovingToDestination = false;
        // Walkable approaches to the sanctuary, checkpoint, observatory and spiral furnace.
        const FVector Stops[]={{12650,1200,640},{14900,-16200,1300},{7500,7200,278},{-8500,-13400,220},
                               {16810,9268,1290},{-11665,-14670,2080}};
        const FRotator Views[]={{19.,-174.6,0.},{11.,4.,0.},{16.,11.,0.},{18.,-165.,0.},
                                {29.,-9.6,0.},{9.,168.5,0.}};
        FVector At;
        FRotator Facing;
        if (Stop==12)
        {
            // Look south across the plaza to the relocated sanctuary's main portal.
            GetPawn()->SetActorLocation(AEclipseBasin::Origin + FVector(17800,-12600,1290),false,nullptr,ETeleportType::TeleportPhysics);
            Boom->SetWorldRotation(FRotator(14.,180.,0.));
            return;
        }
        if (AEclipseBasin::StationView(Stop-6,At,Facing))
        {
            GetPawn()->SetActorLocation(AEclipseBasin::Origin + At,false,nullptr,ETeleportType::TeleportPhysics);
            Boom->SetWorldRotation(Facing);
            return;
        }
        const int32 I=FMath::Clamp(Stop,0,5);
        GetPawn()->SetActorLocation(AEclipseBasin::Origin + Stops[I],false,nullptr,ETeleportType::TeleportPhysics);
        Boom->SetWorldRotation(Views[I]);
    }
#endif
}

void AFarmPlayerController::FarmFirstPerson()
{
    if (VRRig) return;
    if (IsVaulting()) return;
    if (IsIncapacitated()) return;
    CloseKit();
    StopFire();
    StopAim();
    ResetShoulderAim();
    if (IsDriving())
    {
        Rover->SetCabin(!Rover->InCabin());
        if (Terminal) Terminal->Refresh();
        return;
    }
    if (bFirstPerson)
    {
        if (bReturnToShoulder || bJetpackActive) FarmExplore();
        else if (StandForTravel()) RestoreFarmView();
        return;
    }
    APawn* Visitor = GetPawn();
    if (!Visitor || (Terminal && Terminal->Modal()) || !Visitor->FindComponentByClass<UCameraComponent>()) return;
    bReturnToShoulder = Exploring();
    if (!bReturnToShoulder) FarmExplore();
    USpringArmComponent* Boom = ExploreArm.Get();
    if (!Boom || Boom->GetOwner() != Visitor) return;
    bMovingToDestination = false;
    ClearSelection();
    bFirstPerson = true;
    ShoulderDistance = Boom->TargetArmLength;
    bSavedCameraLag = Boom->bEnableCameraLag;
    bSavedRotationLag = Boom->bEnableCameraRotationLag;
    Boom->bEnableCameraLag = false;
    Boom->bEnableCameraRotationLag = false;
    Boom->bDoCollisionTest = false;
    Boom->TargetArmLength = 0.f;
    // The pawn's 96 cm half-height capsule protects the camera at 1.64 m.
    // UpdateStance blends the eye height independently of the walk animation.
    Boom->TargetOffset = FVector(0., 0., EyeOffsetZ);
    Boom->SocketOffset = FVector::ZeroVector;
    if (!bReturnToShoulder)
        Boom->SetWorldRotation(FRotator(-5., Visitor->GetActorRotation().Yaw, 0.));

    // Keep the body for external views and shadows without looking through its head.
    TInlineComponentArray<UMeshComponent*> Meshes(Visitor);
    for (UMeshComponent* Mesh : Meshes)
    {
        if (Mesh->FirstPersonPrimitiveType != EFirstPersonPrimitiveType::None || Mesh->ComponentHasTag(TEXT("ExpeditionFX"))) continue;
        Mesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
        WorldMeshes.Add(Mesh);
    }
    EnterFieldView();
    ApplyTravelView();
    SyncFirstPersonInput();
    if (Terminal) Terminal->Refresh();
}

void AFarmPlayerController::LeaveFirstPerson()
{
    if (!bFirstPerson) return;
    ExitFieldView();
    bFirstPerson = false;
    AimHint = NAME_None;
    NextAimCheck = 0.;
    if (USpringArmComponent* Boom = ExploreArm.Get())
    {
        Boom->bEnableCameraLag = bSavedCameraLag;
        Boom->bEnableCameraRotationLag = bSavedRotationLag;
    }
    for (auto& Mesh : WorldMeshes)
        if (Mesh.IsValid()) Mesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
    WorldMeshes.Reset();
    ApplyTravelView();
    SyncFirstPersonInput();
}

void AFarmPlayerController::SyncFirstPersonInput()
{
    // Inspect is non-modal but its plant and pump controls still need a pointer.
    const bool bPage = Terminal && !Terminal->GetPage().IsNone();
    if (bKitMenu || bPage)
    {
        ReleaseCrouch();
        bMovingToDestination = false;
        StopFire();
        bVehicleShot = false;
        bAiming = false;
        if (bSprinting || bSprintRequested)
        {
            bSprintRequested = bSprinting = false;
            ApplyTravelView();
        }
    }
    const bool bCapture = !bKitMenu && !bPage && (bFirstPerson || bAiming || IsDriving());
    if (bLookingWithMouse == bCapture) return;
    bLookingWithMouse = bCapture;
    SetShowMouseCursor(!bCapture);
    if (bCapture) SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
    else if (!Terminal || !Terminal->Modal())
        SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
}

void AFarmPlayerController::UpdateExploreView(float DeltaSeconds)
{
    if (!IsLocalPlayerController()) return;
    USpringArmComponent* Boom = ExploreArm.Get();
    if (!Boom) return;
    if (Boom->GetOwner() != GetPawn())
    {
        RestoreFarmView();
        return;
    }
    float DX = 0.f, DY = 0.f;
    if (bLookingWithMouse || IsInputKeyDown(EKeys::MiddleMouseButton)) GetInputMouseDelta(DX, DY);
    const int32 Yaw = IsInputKeyDown(EKeys::Right) - IsInputKeyDown(EKeys::Left);
    const int32 Pitch = IsInputKeyDown(EKeys::Up) - IsInputKeyDown(EKeys::Down);
    FRotator Look = Boom->GetComponentRotation();
    // Mouse deltas already include the project's 0.07 axis sensitivity.
    if (FMath::Abs(DX)+FMath::Abs(DY)>.04f) bKitClick=false;
    const double MouseScale = (bFirstPerson ? .8 : .23) * (1. - .48*AimAlpha);
    Look.Yaw += 105. * Yaw * DeltaSeconds + DX * MouseScale;
    Look.Pitch = FMath::Clamp(Look.Pitch + 65. * Pitch * DeltaSeconds + DY * MouseScale,
        bFirstPerson ? -85. : -72., bFirstPerson ? 85. : 57.);
    Boom->SetWorldRotation(Look);
}

void AFarmPlayerController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bAwaitingStereo && !TryStartVR())
    {
        if (bStereoOnly) return;
        if (GetWorld()->GetRealTimeSeconds() > 10.) bAwaitingStereo = false;
    }
    if (Arrival && TickArrival()) return;
    TickInjury();
    if (VRRig)
    {
        if (!VRRig->Step(DeltaSeconds, bStereoOnly))
        {
            StopVR();
            if (bStereoOnly)
            {
                bAwaitingStereo = true;
                return;
            }
            CreateDesktopTerminal();
            OfferControls();
            UE_LOG(LogTemp, Display, TEXT("AshFarm stereo session ended. Desktop controls restored."));
        }
        return;
    }
    if (IsVaulting()) UpdateVault(DeltaSeconds);
    TickFieldView(DeltaSeconds);
    if (IsIncapacitated() || bKitMenu) return;
    if (PendingPlaneRestore.IsValid() && !PendingPlaneRestore->IsFalling())
    {
        PendingPlaneRestore->SetPlaneConstraintEnabled(true);
        PendingPlaneRestore.Reset();
    }
    if (IsDriving())
    {
        UpdateRover(DeltaSeconds);
        return;
    }
    if ((bJetpackActive || WalkingMovement.IsValid()) &&
        (!WalkingMovement.IsValid() || !ExploreArm.IsValid() || ExploreArm->GetOwner()!=GetPawn()))
        RestoreFarmView();
    if (WalkingMovement.IsValid()) UpdateTravel(DeltaSeconds);
    if (Terminal && Rover.IsValid() && GetWorld()->GetRealTimeSeconds()>=NextRoverCheck)
    {
        NextRoverCheck = GetWorld()->GetRealTimeSeconds() + .15;
        // Two car doors can be in range at once. Refresh the model name
        // even when the player never leaves the shared boarding area.
        auto* Candidate = BoardableVehicle();
        if (PromptVehicle.Get()!=Candidate || PromptVehicle.IsStale())
        {
            PromptVehicle = Candidate;
            Terminal->Refresh();
        }
    }
    if (Exploring())
    {
        if (!ExploreArm.IsValid() || ExploreArm->GetOwner() != GetPawn()) RestoreFarmView();
        SyncFirstPersonInput();
        if (Terminal && !Terminal->GetPage().IsNone()) return;
    }
    if (Terminal && Terminal->Modal()) return;
    UpdateExploreView(DeltaSeconds);
    // Only redraw the prompt when the target changes. Interaction itself
    // always uses a fresh trace at the instant E is pressed.
    if (Exploring() && !bJetpackActive && Terminal && GetWorld()->GetRealTimeSeconds()>=NextAimCheck)
    {
        NextAimCheck=GetWorld()->GetRealTimeSeconds()+.10;
        FHitResult Hit;
        AActor* Focus = !bBuildMode && TraceFarmActor(Hit) ? Hit.GetActor() : nullptr;
        FName Hint;
        if (auto* Supplies=GetWorld()->GetSubsystem<UCitySupplies>(); Supplies && Supplies->Focus(*this,AimDetail))
            Hint="CitySupply";
        else if (const auto* Crate=Cast<AExpeditionCache>(Focus))
            Hint=Crate->bCollected?"Empty":Crate->RestockRemaining()>0.f?"Restock":Crate->CacheId=="FarmArmory"?"Armory":"Supply";
        else if (const auto* Relay=Cast<ACityRelay>(Focus))
        {
            Hint="CityRelay";
            AimDetail=Relay->GetPrompt();
        }
        else if (Cast<AWatchGun>(Focus)) Hint="Sentry";
        else if (const auto* Gate=Cast<AFarmGate>(Focus))
        {
            Hint="Gate";
            AimDetail=Gate->GetPrompt();
        }
        else if (Cast<AHandPump>(Focus)) Hint="Well";
        else if (Cast<APlantBed>(Focus)) Hint="Field";
        else if (Cast<AAshFarmWarehouse>(Focus)) Hint="Store";
        else if (const auto* Lab=Cast<ASeedLab>(Focus))
        {
            if (Lab->CanUse(this)) Hint=Lab->SiteIndex>=0?"Sample":Lab->bHatch?"Hatch":"Lab";
        }
        else if (const auto* Panel=Cast<AGreylineConsole>(Focus))
        {
            if (Panel->CanUse(this)) Hint=Panel->bResidence ? "Dwelling" : "Annex";
        }
        else if (Focus && Focus->GetClass()->ImplementsInterface(UFarmInteractable::StaticClass()))
            Hint="Use";
        else if (IsValid(Basin) && Basin->CanUsePointer(this,true)) Hint="Basin";
        else if (!bBuildMode && CanVault()) Hint="Vault";
        if (Hint!=AimHint)
        {
            AimHint=Hint;
            Terminal->Refresh();
        }
    }
    if (bBuildMode)
    {
        UpdateBuildPreview();
    }
    else
    {
        bBuildPreviewValid = false;
    }
    if (bMovingToDestination)
    {
        if (APawn* ControlledPawn = GetPawn())
        {
            FVector ToTarget = MoveDestination - ControlledPawn->GetActorLocation();
            ToTarget.Z = 0.0f;
            if (ToTarget.SizeSquared() <= FMath::Square(60.0f))
            {
                bMovingToDestination = false;
            }
            else
            {
                ControlledPawn->AddMovementInput(ToTarget.GetSafeNormal(), 1.0f);
            }
        }
        else
        {
            bMovingToDestination = false;
        }
    }
    if (!bFirstPerson && !GetSelectedFarmActor()) SelectedActor.Reset();
}

void AFarmPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    RemoveInjury();
    RemoveArrival();
    StopVR();
    CloseKit();
    if (MountGhost) CancelBuildMode();
    if (IsDriving()) Rover->Dismount(true);
    if (Terminal) { Terminal->DeactivateWidget(); Terminal->RemoveFromParent(); Terminal = nullptr; }
    RestoreFarmView();
    if (PendingPlaneRestore.IsValid()) PendingPlaneRestore->SetPlaneConstraintEnabled(true);
    ClearSelection();
    Super::EndPlay(EndPlayReason);
}

void AFarmPlayerController::FarmHints()
{
    if (AFarmEventHUD* Hints = Cast<AFarmEventHUD>(GetHUD()))
    {
        if (Hints->AreHintsOpen()) Hints->CloseHints();
        else Hints->OpenHints();
    }
}
