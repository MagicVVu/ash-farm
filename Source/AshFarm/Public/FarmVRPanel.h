#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FarmVRPanel.generated.h"

class AFarmPlayerController;
struct FFarmVRReadout;

/** World-space field terminal. The VR rig owns selection, reach and pointer capture. */
UCLASS()
class ASHFARM_API UFarmVRPanel : public UUserWidget
{
    GENERATED_BODY()

public:
    void RefreshPanel(AFarmPlayerController* PC);
    bool BeginVisit(APawn* Pawn);
    void ClearContext();
    void ShowConstruction();
    void ShowControls(int32 Step = 0);
    bool ShowingControls() const { return ControlsPage != INDEX_NONE; }
    bool ControlsCloseRequested() const { return bCloseControls; }
    FName PlacementRequest() const { return Placement; }
    bool StillInRange(APawn* Pawn) const;
    bool VisitingClinic() const;
    bool TravelRequested() const;
    bool TravelToFloor(APawn* Pawn);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    int32 ControlsPage = INDEX_NONE;
    bool bCloseControls = false;
    FReply ControlsAction(FName Action);
    FReply ActivateKey(FName Action);
    TSharedPtr<FFarmVRReadout> Readout;
    TWeakObjectPtr<AActor> Subject;
    int32 StockPage = 0;
    bool bLabSeeds = false;
    bool bConstruction = false;
    FName Placement;
    FString Feedback;
    double FeedbackUntil = 0;
};
