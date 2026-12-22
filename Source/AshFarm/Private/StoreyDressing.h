#pragma once

#include "CoreMinimal.h"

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

void Dress(const FRoom& Room,FPlace Box);
}
