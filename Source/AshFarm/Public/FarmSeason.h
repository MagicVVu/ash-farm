#pragma once
#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "FarmSeason.generated.h"

UCLASS()
class ASHFARM_API AFarmLedger : public APlayerState
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly,Category="Session")
    int32 Deliveries=0;
};

UCLASS(Config=Game)
class ASHFARM_API UGreylineInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, BlueprintReadOnly,Category="Session")
    int32 PreferredSpeed=1;
    bool bPlayed=false;
    bool bArrivalShown=false;
    int32 PreviousScore=0;
};

UCLASS()
class ASHFARM_API AFarmSeason : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    int32 Day=1;
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    int32 Minute=360;
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    FString Weather=TEXT("Clear");
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    int32 Harvested=0;
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    int32 Jobs=0;
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    int32 Facilities=0;
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    int32 Score=0;
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    FName Result;
    FSimpleMulticastDelegate Changed;
    DECLARE_MULTICAST_DELEGATE_OneParam(FDayChanged,int32);
    FDayChanged DayChanged;
};
