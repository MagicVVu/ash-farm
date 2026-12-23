#pragma once

#include "CoreMinimal.h"

enum class ECitySupply : uint8;

namespace Storeys
{
// Clear dimensions in cm. The entry is centred on X=0 and faces along +X.
struct FRoom
{
    double Width,Depth,Height;
    int32 Style,Floor,Seed;
};

// Farmstead finish, centre XYZ, full size XYZ, solid, local yaw in degrees.
using FPlace=TFunctionRef<void(const char*,double,double,double,double,double,double,bool,double)>;
// Quantity, base centre and facing in the same room coordinates as the furniture.
using FSupply=TFunctionRef<void(ECitySupply,int32,FVector,double)>;

using FStorage=TFunctionRef<void(FVector,double,FVector2D,bool,ECitySupply,int32)>;
void Dress(const FRoom& Room,FPlace Box,FSupply Supply,FStorage Storage);
}
