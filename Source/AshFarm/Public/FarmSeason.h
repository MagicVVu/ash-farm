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
    UFUNCTION(BlueprintPure,Category="Accounts")
    int32 GetBalance() const { return Balance; }
    UFUNCTION(BlueprintPure,Category="Accounts")
    bool CanAfford(int32 Cost) const { return Cost>=0 && Balance>=Cost; }
    UFUNCTION(BlueprintCallable,Category="Accounts")
    bool TrySpend(int32 Cost);
    UFUNCTION(BlueprintCallable,Category="Accounts")
    bool AddFunds(int32 Amount);
    UPROPERTY(BlueprintReadOnly,Category="Accounts")
    int32 Deliveries=0;
    FSimpleMulticastDelegate Changed;
private:
    // Trade commits both inventories before sending the balance notification.
    friend class UTradeSubsystem;
    bool PostBalanceDelta(int32 Delta);
    int32 Balance=0;
};

UCLASS(Config=Game)
class ASHFARM_API UGreylineInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, BlueprintReadOnly,Category="Session")
    int32 PreferredSpeed=1;
    bool bPlayed=false;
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
    /** Manual ambient precipitation; independent of the scheduled acid rain/sandstorm/radiation damage cycle. */
    UPROPERTY(BlueprintReadOnly,Category="Calendar")
    FString Weather=TEXT("Clear");
    /** Manual ambient weather selection; independent from the scheduled destructive hazards. */
    UFUNCTION(BlueprintCallable,Category="Calendar|Weather")
    bool SetWeather(FName Mode);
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
