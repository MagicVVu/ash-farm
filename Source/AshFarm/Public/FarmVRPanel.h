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
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    FReply ActivateKey(FName Action);
    TSharedPtr<FFarmVRReadout> Readout;
    TWeakObjectPtr<AActor> Subject;
    int32 StockPage = 0;
    FString Feedback;
    double FeedbackUntil = 0;
};
