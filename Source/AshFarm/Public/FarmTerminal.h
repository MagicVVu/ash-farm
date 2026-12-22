#pragma once
#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "FarmEventSubsystem.h"
#include "FarmTerminal.generated.h"

UCLASS()
class ASHFARM_API UFarmTerminal : public UCommonActivatableWidget
{
    GENERATED_BODY()
public:
    bool VisitEast();
    UFUNCTION(BlueprintCallable, Category="Greyline")
    void Command(FName Action);

    UFUNCTION(BlueprintCallable, Category="Greyline")
    void SetTradeOffers(const TArray<FText>& Offers);

    UFUNCTION(BlueprintCallable, Category="Greyline")
    void Notify(const FString& Message);

    UFUNCTION(BlueprintPure, Category="Greyline")
    FName GetPage() const { return Page; }

    bool Modal() const { return !Page.IsNone() && Page != "Inspect"; }
    void SelectionChanged();
    void Refresh();
    // The permanent HUD must leave movement and camera keys available to the pawn.
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override
    {
        return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::CaptureDuringMouseDown, false);
    }
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry&, const FKeyEvent&) override;
private:
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UNativeWidgetHost> ConsoleSurface;
    UFUNCTION()
    void OnChange(const FFarmEvent& E);
    UFUNCTION()
    void Lost(AActor* Actor);
    UFUNCTION()
    void ObservedLost(AActor* Actor);
    void DetachObserved(bool bRestorePlayer);
    void Bind(bool bEnable);
    void Show(FName NewPage);
    void ObserveAnimal(class ABasinAnimal* Animal,bool bClan);
    void RefreshFromEvent();
    void SyncSeason();
    void SyncTrade();
    void RepairFacility(AActor* Facility);
    void ClearMessage();
    int32 LotSize=1;
    bool bDisplayedRest=false;
    FName Page, Filter;
    FString NurseLine;
    FString Message;
    TArray<FText> Listings;
    TWeakObjectPtr<AActor> Target;
    FTimerHandle Dismiss,Watch,DeferredRefresh,WarningTimer;
    TWeakObjectPtr<class ABasinAnimal> Observed;
    FName WildlifeTab="FieldLand";
    TMap<FName,int32> SelectedClans;
    FString FieldNote;
    TSharedPtr<class SOverlay> Surface;
};
