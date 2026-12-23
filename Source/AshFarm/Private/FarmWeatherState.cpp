#include "FarmSeason.h"
#include "FarmWeather.h"
#include "EngineUtils.h"

bool AFarmSeason::SetWeather(FName Mode)
{
    const FString Name=Mode.ToString();
    if(Name!=TEXT("Clear")&&Name!=TEXT("Cloudy")&&Name!=TEXT("Overcast")&&Name!=TEXT("Rain")&&Name!=TEXT("Snow"))return false;
    if(Weather==Name)return true;
    Weather=Name;
    if(UWorld* World=GetWorld())
    {
        AFarmWeatherVisuals* Visuals=nullptr;
        for(TActorIterator<AFarmWeatherVisuals> It(World);It;++It){Visuals=*It;break;}
        if(!Visuals)Visuals=World->SpawnActor<AFarmWeatherVisuals>();
        if(Visuals)Visuals->SetPrecipitation(Mode);
    }
    Changed.Broadcast();
    return true;
}
