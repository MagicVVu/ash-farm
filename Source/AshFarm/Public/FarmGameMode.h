#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FarmGameMode.generated.h"

class UFarmStockRuleComponent;

/** Main-map rules that keep the existing top-down pawn and use farm controls. */
UCLASS(Config=Game)
class ASHFARM_API AFarmGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFarmGameMode();
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UFUNCTION(BlueprintCallable,Category="Rules")
    void Speed(int32 Multiplier);
    UFUNCTION(BlueprintPure,Category="Rules")
    int32 GetRate() const { return Rate; }
    UFUNCTION(BlueprintCallable,Category="Rules")
    void RestartSeason();
    void Record(int32 Yield, int32 Builds, int32 Jobs);
    UPROPERTY(Config,BlueprintReadOnly,Category="Rules")
    int32 StartingCredits=500;
    UPROPERTY(Config,BlueprintReadOnly,Category="Rules")
    float DaySeconds=3600;
    UPROPERTY(Config,BlueprintReadOnly,Category="Rules")
    int32 Deadline=7;
    UPROPERTY(Config,BlueprintReadOnly,Category="Rules")
    int32 TargetProduce=5;
    UPROPERTY(Config,BlueprintReadOnly,Category="Rules")
    int32 TargetFacilities=1;
    UPROPERTY(Config,BlueprintReadOnly,Category="Rules")
    int32 Difficulty=1;
private:
    void Evaluate();
    void InitializeLighting();
    void Lighting();
    int32 Rate=1;
    double Remainder=0;
    float SecondsSinceLighting=0;
    TWeakObjectPtr<class UDirectionalLightComponent> Sun;
    TWeakObjectPtr<class UDirectionalLightComponent> Moon;
    TWeakObjectPtr<class USkyLightComponent> Sky;
    TWeakObjectPtr<class USkyAtmosphereComponent> Atmosphere;
    float DawnYaw=0.f;
    float DayIntensity=1;
    TWeakObjectPtr<class AFarmWeatherVisuals> WeatherVisuals;
    float DaySkyIntensity=1;
    FLinearColor DaySkyLuminance;
    FLinearColor DayColor;
    TWeakObjectPtr<class UExponentialHeightFogComponent> BasinFog;
    TWeakObjectPtr<class UMaterialInstanceDynamic> WindblownSand;
    float DayFogDensity=0.f;
    FLinearColor DayFogColor;
    FLinearColor DaySunScatter;
public:

    UFUNCTION(BlueprintPure, Category = "Farm|Rules")
    int32 GetLowStockEventCount() const;

    UFUNCTION(BlueprintPure, Category = "Farm|Rules")
    int32 GetLowStockReminderCount() const;

private:
    UPROPERTY(VisibleDefaultsOnly, Category = "Farm|Rules")
    TObjectPtr<UFarmStockRuleComponent> StockRules;
};
